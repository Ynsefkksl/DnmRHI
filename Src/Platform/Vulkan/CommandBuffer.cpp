#include <DnmRHI/Utility/Counter.hpp>
#include <DnmRHI/Platform/Vulkan/CommandBuffer.hpp>
#include <DnmRHI/Platform/Vulkan/GraphicsPipeline.hpp>
#include <DnmRHI/Platform/Vulkan/ComputePipeline.hpp>
#include <DnmRHI/Platform/Vulkan/DescriptorManager.hpp>
#include <DnmRHI/Platform/Vulkan/ImageView.hpp>

namespace DnmRHI::Vk {
    namespace Utility {
        static constexpr Sync GetSyncFromImageLayout(vk::ImageLayout image_layout, ImageFlags flags, b8 color_format) noexcept {
            switch (image_layout) {
                case vk::ImageLayout::eGeneral: {
                    Sync sync{};
                    if (flags.Has(DnmRHI::ImageFlagBit::eAttachment)) {
                        sync.stage |= vk::PipelineStageFlagBits2::eColorAttachmentOutput;
                        sync.access |= vk::AccessFlagBits2::eColorAttachmentRead | vk::AccessFlagBits2::eColorAttachmentWrite;
                    }
                    if (flags.Has(DnmRHI::ImageFlagBit::eVariableRateShadingAttachment)) {
                        sync.stage |= vk::PipelineStageFlagBits2::eFragmentShadingRateAttachmentKHR;
                        sync.access |= vk::AccessFlagBits2::eFragmentShadingRateAttachmentReadKHR;
                    }
                    if (flags.Has(DnmRHI::ImageFlagBit::eCopyDst)) {
                        sync.stage |= vk::PipelineStageFlagBits2::eTransfer;
                        sync.access |= vk::AccessFlagBits2::eTransferWrite;
                    }
                    if (flags.Has(DnmRHI::ImageFlagBit::eCopySrc)) {
                        sync.stage |= vk::PipelineStageFlagBits2::eTransfer;
                        sync.access |= vk::AccessFlagBits2::eTransferRead;
                    }
                    return sync;
                }
                case vk::ImageLayout::eTransferSrcOptimal: return {
                                    vk::PipelineStageFlagBits2::eTransfer, 
                                    vk::AccessFlagBits2::eTransferRead
                                };
                case vk::ImageLayout::eTransferDstOptimal: return {
                                    vk::PipelineStageFlagBits2::eTransfer, 
                                    vk::AccessFlagBits2::eTransferWrite
                                };
                case vk::ImageLayout::eReadOnlyOptimal: return {
                                    color_format ? vk::PipelineStageFlagBits2::eAllGraphics : 
                                                        vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests | vk::PipelineStageFlagBits2::eAllGraphics, 
                                    color_format ? vk::AccessFlagBits2::eShaderSampledRead : 
                                                        vk::AccessFlagBits2::eDepthStencilAttachmentRead | vk::AccessFlagBits2::eShaderSampledRead
                                };
                case vk::ImageLayout::eAttachmentOptimal: return {
                                    color_format ? vk::PipelineStageFlagBits2::eColorAttachmentOutput : 
                                                        vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests, 
                                    color_format ? vk::AccessFlagBits2::eColorAttachmentRead | vk::AccessFlagBits2::eColorAttachmentWrite : 
                                                        vk::AccessFlagBits2::eDepthStencilAttachmentRead | vk::AccessFlagBits2::eDepthStencilAttachmentWrite
                                };
                case vk::ImageLayout::eFragmentShadingRateAttachmentOptimalKHR: return {
                                    vk::PipelineStageFlagBits2::eFragmentShadingRateAttachmentKHR, 
                                    vk::AccessFlagBits2::eFragmentShadingRateAttachmentReadKHR
                                };
            default: std::unreachable();
            }
        }
    }

    Result CommandBuffer::IBegin(bool one_time_submit) noexcept {
        // TODO: handle result
        if (GetVkDevice.GetDevice().resetCommandPool(c_command_pool) != vk::Result::eSuccess) 
            return Result::eUnknown;

        // TODO: handle result
        if (c_command_buffer.begin(
            vk::CommandBufferBeginInfo{}
                .setFlags(one_time_submit ? vk::CommandBufferUsageFlagBits::eOneTimeSubmit : vk::CommandBufferUsageFlagBits{})
        ) != vk::Result::eSuccess) return Result::eUnknown;

        // for safe buffer read
        {
            const auto mem_barrier
                = vk::MemoryBarrier2{}
                    .setSrcStageMask(vk::PipelineStageFlagBits2::eHost)
                    .setSrcAccessMask(vk::AccessFlagBits2::eHostWrite)
                    ;
    
            const auto dependency_info 
                = vk::DependencyInfo{}
                    .setMemoryBarriers(mem_barrier);
    
            c_command_buffer.pipelineBarrier2(dependency_info);
        }

        GetVkDevice.GetDescriptorManager()->BindCommandBuffer(c_command_buffer);
        m_used_swapchain_images.clear();
        return Result::eSuccess;
    }

    Result CommandBuffer::IEnd() noexcept {
        for (const auto &[image, layouts] : m_image_layouts) {
            if (image->IsSwapchainImage()) continue;
            // color/depth
            if (image->c_default_layout != layouts[0] && vk::ImageLayout::eUndefined != layouts[0]) {
                m_image_barriers.emplace_back(
                    Utility::GetSyncFromImageLayout(layouts[0], image->GetDesc().flags, 
                        IsColorFormat(image->GetDesc().format)),
                    Sync{},
                    image,
                    ImageSubresource{}.SetLayerCount(0).SetMipmapCount(0),
                    layouts[0],
                    image->c_default_layout
                );
            }
            // stencil
            if (image->c_default_layout != layouts[1] && vk::ImageLayout::eUndefined != layouts[1]) {
                m_image_barriers.emplace_back(
                    Utility::GetSyncFromImageLayout(layouts[1], image->GetDesc().flags, false),
                    Sync{},
                    image,
                    ImageSubresource{}.SetLayerCount(0).SetMipmapCount(0),
                    layouts[1],
                    image->c_default_layout
                );
            }
        }
        InternalBarrier();
        // TODO: handle result
        if (c_command_buffer.end() != vk::Result::eSuccess) return Result::eUnknown;

        m_image_layouts.clear();

        return Result::eSuccess;
    }

    Result CommandBuffer::IReset() noexcept {
        // TODO: handle result
        if (GetVkDevice.GetDevice().resetCommandPool(c_command_pool) != vk::Result::eSuccess) return Result::eUnknown;
        return Result::eSuccess;
    }

    // General Queue Commands
    Result CommandBuffer::IBeginRenderPass(const RenderPassDesc &desc) noexcept {
        const auto read_only_depth = desc.flags.Has(RenderPassFlagBit::eReadOnlyDepth);
        const auto read_only_stencil = desc.flags.Has(RenderPassFlagBit::eReadOnlyStencil);

        if (!GetVkDeviceFeatures.unified_image_layouts) {
            for (const auto &attachment : desc.attachments) {
                const auto *vk_image = static_cast<const Vk::Image *>(attachment.image_view->GetDesc().image);
                const auto *vk_resolve_image = attachment.resolve_image_view ? static_cast<const Vk::Image *>(attachment.resolve_image_view->GetDesc().image) : nullptr;

                const auto image_layout = GetImageLayout(attachment.image_view->GetDesc().image);
                const auto resolve_image_layout = attachment.resolve_image_view ? GetImageLayout(attachment.resolve_image_view->GetDesc().image) : vk::ImageLayout::eUndefined;

                if (image_layout != vk_image->c_attachment_image_layout) {
                    m_image_barriers.emplace_back(
                            //TODO:
                            Sync{}, 
                            Sync{
                                vk::PipelineStageFlagBits2::eColorAttachmentOutput, 
                                attachment.load_op == AttachmentLoadOp::eLoad ? vk::AccessFlagBits2::eColorAttachmentWrite | vk::AccessFlagBits2::eColorAttachmentRead : vk::AccessFlagBits2::eColorAttachmentRead},
                            vk_image,
                            ImageSubresource{}
                                .SetAspectFlags(DnmRHI::AspectFlagBit::eColor)
                                .SetBaseLayer(0)
                                .SetBaseMipmap(0)
                                .SetLayerCount(vk_image->GetDesc().type == ImageType::e2D ? vk_image->GetDesc().extent.depth : 1)
                                .SetMipmapCount(vk_image->GetDesc().mipmap_count),
                            image_layout,
                            vk_image->c_attachment_image_layout
                    );
                    SetImageLayout(vk_image, vk_image->c_attachment_image_layout);
                }
                if (vk_resolve_image != nullptr && (image_layout != vk_resolve_image->c_attachment_image_layout)) {
                    m_image_barriers.emplace_back(
                            //TODO:
                            Sync{}, 
                            Sync{vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::AccessFlagBits2::eColorAttachmentWrite},
                            vk_resolve_image,
                            ImageSubresource{}
                                .SetAspectFlags(DnmRHI::AspectFlagBit::eColor)
                                .SetBaseLayer(0)
                                .SetBaseMipmap(0)
                                .SetLayerCount(vk_resolve_image->GetDesc().type == ImageType::e2D ? vk_resolve_image->GetDesc().extent.depth : 1)
                                .SetMipmapCount(vk_resolve_image->GetDesc().mipmap_count),
                            image_layout,
                            vk_resolve_image->c_attachment_image_layout
                    );
                    SetImageLayout(vk_resolve_image, vk_resolve_image->c_attachment_image_layout);
                }
            }

            if (desc.depth_stencil_attachment.image_view) {
                vk::PipelineStageFlags2 stage_flags{};

                if (desc.flags.Has(DnmRHI::RenderPassFlagBit::eEarlyDepthStencil)) {
                    stage_flags |= vk::PipelineStageFlagBits2::eEarlyFragmentTests;
                }
                if (desc.flags.Has(DnmRHI::RenderPassFlagBit::eLateDepthStencil)) {
                    stage_flags |= vk::PipelineStageFlagBits2::eLateFragmentTests;
                }
                if (!desc.flags.Has(DnmRHI::RenderPassFlagBit::eLateDepthStencil) && !desc.flags.Has(DnmRHI::RenderPassFlagBit::eLateDepthStencil)) {
                    stage_flags |= vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests;
                }

                const auto *vk_image = static_cast<const Vk::Image *>(desc.depth_stencil_attachment.image_view->GetDesc().image);
                const auto *vk_depth_resolve_image = desc.depth_stencil_attachment.resolve_image_view ? static_cast<const Vk::Image *>(desc.depth_stencil_attachment.resolve_image_view->GetDesc().image) : nullptr;
                const auto *vk_stencil_resolve_image = desc.depth_stencil_attachment.stencil_resolve_image_view ? static_cast<const Vk::Image *>(desc.depth_stencil_attachment.stencil_resolve_image_view->GetDesc().image) : nullptr;

                const auto curr_depth_image_layout = GetImageLayout(vk_image);
                const auto curr_stencil_image_layout = GetImageLayout(vk_image, true);
                const auto curr_depth_resolve_image_layout = vk_depth_resolve_image ? GetImageLayout(vk_depth_resolve_image) : vk::ImageLayout::eUndefined;
                const auto curr_stencil_resolve_image_layout = vk_stencil_resolve_image ? GetImageLayout(vk_stencil_resolve_image, true) : vk::ImageLayout::eUndefined;

                const auto depth_image_layout = read_only_depth ? vk_image->c_read_only_attachment_image_layout : vk_image->c_attachment_image_layout;
                const auto stencil_image_layout = read_only_stencil ? vk_image->c_read_only_attachment_image_layout : vk_image->c_attachment_image_layout;

                if (curr_depth_image_layout != depth_image_layout) {
                    m_image_barriers.emplace_back(
                            //TODO:
                            Sync{}, 
                            Sync{
                                stage_flags, 
                                read_only_depth ? vk::AccessFlagBits2::eDepthStencilAttachmentRead : vk::AccessFlagBits2::eDepthStencilAttachmentRead | vk::AccessFlagBits2::eDepthStencilAttachmentWrite
                            },
                            vk_image,
                            ImageSubresource{}
                                .SetAspectFlags(DnmRHI::AspectFlagBit::eDepth)
                                .SetBaseLayer(0)
                                .SetBaseMipmap(0)
                                .SetLayerCount(vk_image->GetDesc().type == ImageType::e2D ? vk_image->GetDesc().extent.depth : 1)
                                .SetMipmapCount(vk_image->GetDesc().mipmap_count),
                            curr_depth_image_layout,
                            depth_image_layout
                    );
                    SetImageLayout(vk_image, depth_image_layout);
                }
                if (curr_stencil_image_layout != stencil_image_layout) {
                    m_image_barriers.emplace_back(
                            //TODO:
                            Sync{}, 
                            Sync{
                                stage_flags, 
                                read_only_stencil ? vk::AccessFlagBits2::eDepthStencilAttachmentRead : vk::AccessFlagBits2::eDepthStencilAttachmentRead | vk::AccessFlagBits2::eDepthStencilAttachmentWrite
                            },
                            vk_image,
                            ImageSubresource{}
                                .SetAspectFlags(DnmRHI::AspectFlagBit::eStencil)
                                .SetBaseLayer(0)
                                .SetBaseMipmap(0)
                                .SetLayerCount(vk_image->GetDesc().type == ImageType::e2D ? vk_image->GetDesc().extent.depth : 1)
                                .SetMipmapCount(vk_image->GetDesc().mipmap_count),
                            curr_stencil_image_layout,
                            stencil_image_layout
                    );
                    SetImageLayout(vk_image, stencil_image_layout, true);
                }
                if (vk_depth_resolve_image)
                    if (curr_depth_resolve_image_layout != vk_depth_resolve_image->c_attachment_image_layout) {
                        m_image_barriers.emplace_back(
                                //TODO:
                                Sync{}, 
                                Sync{
                                    stage_flags,
                                    vk::AccessFlagBits2::eDepthStencilAttachmentWrite
                                },
                                vk_depth_resolve_image,
                                ImageSubresource{}
                                    .SetAspectFlags(DnmRHI::AspectFlagBit::eDepth)
                                    .SetBaseLayer(0)
                                    .SetBaseMipmap(0)
                                    .SetLayerCount(vk_depth_resolve_image->GetDesc().type == ImageType::e2D ? vk_depth_resolve_image->GetDesc().extent.depth : 1)
                                    .SetMipmapCount(vk_depth_resolve_image->GetDesc().mipmap_count),
                                curr_depth_resolve_image_layout,
                                vk_depth_resolve_image->c_attachment_image_layout
                        );
                        SetImageLayout(vk_depth_resolve_image, vk_depth_resolve_image->c_attachment_image_layout);
                    }
                if (vk_stencil_resolve_image)
                    if (curr_stencil_resolve_image_layout != vk_stencil_resolve_image->c_attachment_image_layout) {
                        m_image_barriers.emplace_back(
                                //TODO:
                                Sync{}, 
                                Sync{
                                    stage_flags, 
                                    vk::AccessFlagBits2::eDepthStencilAttachmentWrite
                                },
                                vk_stencil_resolve_image,
                                ImageSubresource{}
                                    .SetAspectFlags(DnmRHI::AspectFlagBit::eStencil)
                                    .SetBaseLayer(0)
                                    .SetBaseMipmap(0)
                                    .SetLayerCount(vk_stencil_resolve_image->GetDesc().type == ImageType::e2D ? vk_stencil_resolve_image->GetDesc().extent.depth : 1)
                                    .SetMipmapCount(vk_stencil_resolve_image->GetDesc().mipmap_count),
                                curr_stencil_image_layout,
                                vk_stencil_resolve_image->c_attachment_image_layout
                        );
                        SetImageLayout(vk_stencil_resolve_image, vk_stencil_resolve_image->c_attachment_image_layout, true);
                    }
            }

            InternalBarrier();
        }

        std::array<vk::RenderingAttachmentInfo, c_Max_Color_Attachments> color_attachments;
        vk::RenderingAttachmentInfo depth_attachment;
        vk::RenderingAttachmentInfo stencil_attachment;

        for (const auto i : Counter(desc.attachments.size())) {
            const auto *vk_image = static_cast<const Vk::Image *>(desc.attachments[i].image_view->GetDesc().image);
            const auto *vk_resolve_image = desc.attachments[i].resolve_image_view ? static_cast<const Vk::Image *>(desc.attachments[i].resolve_image_view->GetDesc().image) : nullptr;

            color_attachments[i] = vk::RenderingAttachmentInfo(
                static_cast<const ImageView *>(desc.attachments[i].image_view)->GetImageView(),
                vk_image->c_attachment_image_layout,
                To_Vk(desc.attachments[i].resolve_mode),
                vk_resolve_image ? static_cast<const ImageView *>(desc.attachments[i].resolve_image_view)->GetImageView() : vk::ImageView{},
                vk_resolve_image ? vk_resolve_image->c_attachment_image_layout : vk::ImageLayout{},
                To_Vk(desc.attachments[i].load_op),
                To_Vk(desc.attachments[i].store_op),
                vk::ClearValue{{
                    desc.attachments[i].clear_value.uint_values[0], 
                    desc.attachments[i].clear_value.uint_values[1], 
                    desc.attachments[i].clear_value.uint_values[2],
                    desc.attachments[i].clear_value.uint_values[3]}}
            );
        }

        if (desc.depth_stencil_attachment.image_view) {
            const auto *vk_image = static_cast<const Vk::Image *>(desc.depth_stencil_attachment.image_view->GetDesc().image);
            const auto *vk_resolve_image = desc.depth_stencil_attachment.resolve_image_view ? static_cast<const Vk::Image *>(desc.depth_stencil_attachment.resolve_image_view->GetDesc().image) : nullptr;
            const auto *vk_stencil_resolve_image = desc.depth_stencil_attachment.stencil_resolve_image_view ? static_cast<const Vk::Image *>(desc.depth_stencil_attachment.stencil_resolve_image_view->GetDesc().image) : nullptr;

            depth_attachment = vk::RenderingAttachmentInfo{
                static_cast<const ImageView *>(desc.depth_stencil_attachment.image_view)->GetImageView(),
                read_only_depth ? vk_image->c_read_only_attachment_image_layout : vk_image->c_attachment_image_layout,
                To_Vk(desc.depth_stencil_attachment.resolve_mode),
                vk_resolve_image ? static_cast<const ImageView *>(desc.depth_stencil_attachment.resolve_image_view)->GetImageView() : vk::ImageView{},
                vk_resolve_image ? vk_resolve_image->c_attachment_image_layout : vk::ImageLayout{},
                To_Vk(desc.depth_stencil_attachment.load_op),
                To_Vk(desc.depth_stencil_attachment.store_op),
                vk::ClearValue{}.setDepthStencil(desc.depth_stencil_attachment.depth_clear_value)
            };

            stencil_attachment = vk::RenderingAttachmentInfo{
                static_cast<const ImageView *>(desc.depth_stencil_attachment.image_view)->GetImageView(),
                read_only_stencil ? vk_image->c_read_only_attachment_image_layout : vk_image->c_attachment_image_layout,
                To_Vk(desc.depth_stencil_attachment.stencil_resolve_mode),
                vk_stencil_resolve_image ? static_cast<const ImageView *>(desc.depth_stencil_attachment.stencil_resolve_image_view)->GetImageView() : vk::ImageView{},
                vk_stencil_resolve_image ? vk_stencil_resolve_image->c_attachment_image_layout : vk::ImageLayout{},
                To_Vk(desc.depth_stencil_attachment.stencil_load_op),
                To_Vk(desc.depth_stencil_attachment.stencil_store_op),
                vk::ClearValue{}.setDepthStencil(desc.depth_stencil_attachment.stencil_clear_value)
            };
        }

        vk::Rect2D render_area;

        {
            Extent3D extent;
            u8 mipmap;

            if (!desc.attachments.empty()) {
                extent = desc.attachments[0].image_view->GetDesc().image->GetDesc().extent;
                mipmap = desc.attachments[0].image_view->GetDesc().subresource.base_mipmap;
            }
            else {
                extent = desc.depth_stencil_attachment.image_view->GetDesc().image->GetDesc().extent;
                mipmap = desc.depth_stencil_attachment.image_view->GetDesc().subresource.base_mipmap;
            }

            render_area = vk::Rect2D{
                vk::Offset2D{0, 0},
                vk::Extent2D{static_cast<uint32_t>(extent.width >> mipmap), static_cast<uint32_t>(extent.height >> mipmap)}
            };
        }

        c_command_buffer.beginRendering(
            vk::RenderingInfo{
                // TODO: flags
                vk::RenderingFlagBits{},
                render_area,
                desc.layer_count,
                0,
                static_cast<uint32_t>(desc.attachments.size()),
                color_attachments.data(),
                desc.depth_stencil_attachment.image_view ? &depth_attachment : nullptr,
                IsDepthStencilFormat(desc.depth_stencil_attachment.image_view->GetDesc().image->GetDesc().format) ? &stencil_attachment : nullptr
            }
        );
        return Result::eSuccess;
    }

    Result CommandBuffer::ISetViewport(std::span<const Viewport> viewport) noexcept {
        std::array<vk::Viewport, c_Max_Scissor_Count> vk_viewports;

        for (const auto i : Counter(viewport.size()))
            vk_viewports[i] = vk::Viewport{
                viewport[i].x,
                viewport[i].height + viewport[i].y,
                viewport[i].width,
                -viewport[i].height,
                viewport[i].min_depth,
                viewport[i].max_depth
            };

        c_command_buffer.setViewport(0, viewport.size(), vk_viewports.data());
        return Result::eSuccess;
    }
    Result CommandBuffer::ISetScissor(std::span<const Scissor> scissor) noexcept {
        std::array<vk::Rect2D, c_Max_Scissor_Count> vk_scissors;

        for (const auto i : Counter(scissor.size()))
            vk_scissors[i] = vk::Rect2D{
                vk::Offset2D{scissor[i].x, scissor[i].y},
                vk::Extent2D{scissor[i].width, scissor[i].height}
            };

        c_command_buffer.setScissor(0, scissor.size(), vk_scissors.data());
        return Result::eSuccess;
    }
    Result CommandBuffer::ISetStencilRef(u32 front, u32 back) noexcept {
        c_command_buffer.setStencilReference(vk::StencilFaceFlagBits::eFront, front);
        c_command_buffer.setStencilReference(vk::StencilFaceFlagBits::eBack, back);
        return Result::eSuccess;
    }

    Result CommandBuffer::IDraw(u32 vertex_count, u32 instance_count, u32 first_vertex, u32 first_instance) noexcept {
        c_command_buffer.draw(
            vertex_count,
            instance_count,
            first_vertex,
            first_instance
        );
        return Result::eSuccess;
    }
    Result CommandBuffer::IDrawIndexed(u32 index_count, u32 instance_count, u32 first_index, i32 vertex_offset, u32 first_instance) noexcept {
        c_command_buffer.drawIndexed(
            index_count,
            instance_count,
            first_index,
            vertex_offset,
            first_instance
        );
        return Result::eSuccess;
    }
    Result CommandBuffer::IDrawIndirect(const DrawIndirectDesc &desc) noexcept {
        const auto indirect_buffer = static_cast<const Buffer *>(desc.indirect_buffer)->GetBuffer();
        if (desc.count_buffer == nullptr)
            c_command_buffer.drawIndirect(
                indirect_buffer, 
                desc.indirect_offset, 
                desc.max_draw_or_draw_count,
                desc.command_stride);
        else
            c_command_buffer.drawIndirectCount(
                indirect_buffer,
                desc.indirect_offset,
                static_cast<const Buffer *>(desc.count_buffer)->GetBuffer(),
                desc.count_offset,
                desc.max_draw_or_draw_count,
                desc.command_stride
            );
        return Result::eSuccess;
    }
    Result CommandBuffer::IDrawIndexedIndirect(const DrawIndirectDesc &desc) noexcept {
        const auto indirect_buffer = static_cast<const Buffer *>(desc.indirect_buffer)->GetBuffer();
        if (desc.count_buffer == nullptr)
            c_command_buffer.drawIndexedIndirect(
                indirect_buffer, 
                desc.indirect_offset, 
                desc.max_draw_or_draw_count,
                desc.command_stride);
        else
            c_command_buffer.drawIndexedIndirectCount(
                indirect_buffer,
                desc.indirect_offset,
                static_cast<const Buffer *>(desc.count_buffer)->GetBuffer(),
                desc.count_offset,
                desc.max_draw_or_draw_count,
                desc.command_stride
            );
        return Result::eSuccess;
    }

    Result CommandBuffer::IEndRenderPass() noexcept {
        c_command_buffer.endRendering();
        return Result::eSuccess;
    }
    
    Result CommandBuffer::IBlitImage(const BlitImageDesc &desc) noexcept {
        const auto *vk_src_image = static_cast<const Image *>(desc.src_image);
        const auto *vk_dst_image = static_cast<const Image *>(desc.dst_image);
        const auto src_subresource = To_Vk(desc.src_subresource);
        const auto dst_subresource = To_Vk(desc.dst_subresource);

        if (!GetVkDevice.GetVulkanDeviceFeatures().unified_image_layouts) {
            const auto src_layout = GetImageLayout(vk_src_image);
            const auto dst_layout = GetImageLayout(vk_dst_image);

            const b8 src_need_layout_translation = vk_src_image->c_copy_src_image_layout != src_layout;
            const b8 dst_need_layout_translation = vk_dst_image->c_copy_dst_image_layout != dst_layout;

            if (src_need_layout_translation) {
                m_image_barriers.emplace_back(ImageBarrierDesc{
                        //TODO:
                        Sync{}, 
                        Sync{vk::PipelineStageFlagBits2::eBlit, vk::AccessFlagBits2::eTransferRead},
                        vk_src_image,
                        ImageSubresource{}
                            .SetAspectFlags(desc.src_subresource.aspect_flags)
                            .SetBaseLayer(0)
                            .SetBaseMipmap(0)
                            .SetLayerCount(vk_src_image->GetDesc().type == ImageType::e2D ? vk_src_image->GetDesc().extent.depth : 1)
                            .SetMipmapCount(vk_src_image->GetDesc().mipmap_count),
                        src_layout,
                        vk_src_image->c_copy_src_image_layout
                    });
            }
            if (dst_need_layout_translation) {
                m_image_barriers.emplace_back(ImageBarrierDesc{
                        //TODO:
                        Sync{}, 
                        Sync{vk::PipelineStageFlagBits2::eBlit, vk::AccessFlagBits2::eTransferWrite},
                        vk_dst_image,
                        ImageSubresource{}
                            .SetAspectFlags(desc.dst_subresource.aspect_flags)
                            .SetBaseLayer(0)
                            .SetBaseMipmap(0)
                            .SetLayerCount(vk_dst_image->GetDesc().type == ImageType::e2D ? vk_dst_image->GetDesc().extent.depth : 1)
                            .SetMipmapCount(vk_dst_image->GetDesc().mipmap_count),
                        dst_layout,
                        vk_dst_image->c_copy_dst_image_layout
                    });
            }

            InternalBarrier();

            SetImageLayout(vk_src_image, vk_src_image->c_copy_src_image_layout);
            SetImageLayout(vk_dst_image, vk_dst_image->c_copy_dst_image_layout);
        }

        const auto blit =
            vk::ImageBlit{}
                .setSrcSubresource(src_subresource)
                .setDstSubresource(dst_subresource)
                .setSrcOffsets(std::array<vk::Offset3D, 2>{
                   vk::Offset3D{desc.src_offset[0].x, desc.src_offset[0].y, desc.src_offset[0].z}, 
                    vk::Offset3D{desc.src_offset[1].x, desc.src_offset[1].y, desc.src_offset[1].z}
                })
                .setDstOffsets(std::array<vk::Offset3D, 2>{
                    vk::Offset3D{desc.dst_offset[0].x, desc.dst_offset[0].y, desc.dst_offset[0].z}, 
                    vk::Offset3D{desc.dst_offset[1].x, desc.dst_offset[1].y, desc.dst_offset[1].z}})
                ;

        c_command_buffer.blitImage(
            vk_src_image->GetImage(), vk_src_image->c_copy_src_image_layout, 
            vk_dst_image->GetImage(), vk_dst_image->c_copy_dst_image_layout,
            blit,
            To_Vk(desc.filter)
        );
        return Result::eSuccess;
    }
    // TODO:
    Result CommandBuffer::IResolveImage(const ResolveImageDesc &desc) noexcept {
        assert(false && "vulkan IResolveImage not implamented");
        return Result::eSuccess;
    }
    
    Result CommandBuffer::IBindIndexBuffer(const DnmRHI::Buffer &buffer, u64 offset, IndexType index_type) noexcept {
        c_command_buffer.bindIndexBuffer(   
            static_cast<const Buffer &>(buffer).GetBuffer(),
            offset,
            To_Vk(index_type)
        );
        return Result::eSuccess;
    }
    Result CommandBuffer::IBindPipeline(const DnmRHI::GraphicsPipeline &pipeline) noexcept {
        c_command_buffer.bindPipeline(vk::PipelineBindPoint::eGraphics, static_cast<const Vk::GraphicsPipeline &>(pipeline).GetPipeline());
        return Result::eSuccess;
    }
    Result CommandBuffer::IPrepareForPresent(SyncInfo before_sync, const DnmRHI::Image &swapchain_image) noexcept {
        const auto &vk_image_ptr = static_cast<const Vk::Image &>(swapchain_image);
        if (!m_image_layouts.contains(&vk_image_ptr)) return Result::eSuccess;

        m_image_barriers.emplace_back(ImageBarrierDesc{
                To_Vk(before_sync),
                Sync{},
                &vk_image_ptr,
                ImageSubresource{}
                    .SetLayerCount(0)
                    .SetMipmapCount(0)
                    .SetAspectFlags(AspectFlagBit::eColor),
                m_image_layouts[&vk_image_ptr][0],
                vk::ImageLayout::ePresentSrcKHR
            });

        InternalBarrier();
        m_used_swapchain_images.emplace_back(vk_image_ptr.GetSwapchain(), vk_image_ptr.GetSwapchainImageIndex());
        return Result::eSuccess;
    }

    Result CommandBuffer::IDispatchMesh(u32 x, u32 y, u32 z) noexcept {
        c_command_buffer.drawMeshTasksEXT(x, y, z);
        return Result::eSuccess;
    }
    Result CommandBuffer::IDispatchMeshIndirect(const DrawIndirectDesc &desc) noexcept {
        const auto indirect_buffer = static_cast<const Buffer *>(desc.indirect_buffer)->GetBuffer();
        if (desc.count_buffer == nullptr)
            c_command_buffer.drawMeshTasksIndirectEXT(
                indirect_buffer, 
                desc.indirect_offset, 
                desc.max_draw_or_draw_count,
                desc.command_stride);
        else
            c_command_buffer.drawMeshTasksIndirectCountEXT(
                indirect_buffer,
                desc.indirect_offset,
                static_cast<const Buffer *>(desc.count_buffer)->GetBuffer(),
                desc.count_offset,
                desc.max_draw_or_draw_count,
                desc.command_stride
            );
        return Result::eSuccess;
    }
    // General Queue Commands
    
    // Compute Queue Commands
    Result CommandBuffer::IDispatch(u32 x, u32 y, u32 z) noexcept {
        c_command_buffer.dispatch(
            x, y, z
        );
        return Result::eSuccess;
    }
    Result CommandBuffer::IDispatchIndirect(const DnmRHI::Buffer &buffer, u32 offset) noexcept {
        c_command_buffer.dispatchIndirect(
            static_cast<const Buffer &>(buffer).GetBuffer(),
            offset
        );
        return Result::eSuccess;
    }

    Result CommandBuffer::IBeginConditionalRendering(const DnmRHI::Buffer &buffer, u32 offset, bool is_inverted) noexcept {
        c_command_buffer.beginConditionalRenderingEXT(
            vk::ConditionalRenderingBeginInfoEXT{}
                .setBuffer(static_cast<const Buffer &>(buffer).GetBuffer())
                .setOffset(offset)
                .setFlags(is_inverted ? vk::ConditionalRenderingFlagBitsEXT::eInverted : vk::ConditionalRenderingFlagBitsEXT{})
        );
        return Result::eSuccess;
    }
    Result CommandBuffer::IEndConditionalRendering() noexcept {
        c_command_buffer.endConditionalRenderingEXT();
        return Result::eSuccess;
    }

    Result CommandBuffer::IPushConstant(const void *data, u32 size, u32 offset) noexcept {
        GetVkDevice.GetDescriptorManager()->PushConstants(c_command_buffer, data, size, offset);
        return Result::eSuccess;
    }
    Result CommandBuffer::IBindPipeline(const DnmRHI::ComputePipeline &pipeline) noexcept {
        c_command_buffer.bindPipeline(vk::PipelineBindPoint::eCompute, static_cast<const Vk::ComputePipeline &>(pipeline).GetPipeline());
        return Result::eSuccess;
    }
    // Compute Queue Commands

    // Copy Queue Commands
    Result CommandBuffer::ICopyBuffer(const BufferCopyDesc &desc) noexcept {
        const auto copy_region
            = vk::BufferCopy{}
                .setSize(desc.size)
                .setDstOffset(desc.dst_offset)
                .setSrcOffset(desc.src_offset);

        c_command_buffer.copyBuffer(
            static_cast<const Buffer *>(desc.src_buffer)->GetBuffer(),
            static_cast<const Buffer *>(desc.dst_buffer)->GetBuffer(),
            copy_region
        );
        return Result::eSuccess;
    }
    Result CommandBuffer::ICopyImage(const ImageCopyDesc &desc) noexcept {
        const auto *vk_src_image = static_cast<const Image *>(desc.src_image);
        const auto *vk_dst_image = static_cast<const Image *>(desc.dst_image);
        const auto src_subresource = To_Vk(desc.src_subresource);
        const auto dst_subresource = To_Vk(desc.dst_subresource);

        if (!GetVkDevice.GetVulkanDeviceFeatures().unified_image_layouts) {
            const auto src_layout = GetImageLayout(vk_src_image);
            const auto dst_layout = GetImageLayout(vk_dst_image);

            const b8 src_need_layout_translation = vk_src_image->c_copy_src_image_layout != src_layout;
            const b8 dst_need_layout_translation = vk_dst_image->c_copy_dst_image_layout != dst_layout;

            if (src_need_layout_translation) {
                m_image_barriers.emplace_back(ImageBarrierDesc{
                        //TODO:
                        Sync{}, 
                        Sync{vk::PipelineStageFlagBits2::eCopy, vk::AccessFlagBits2::eTransferRead},
                        vk_src_image,
                        ImageSubresource{}
                            .SetAspectFlags(desc.src_subresource.aspect_flags)
                            .SetBaseLayer(0)
                            .SetBaseMipmap(0)
                            .SetLayerCount(vk_src_image->GetDesc().type == ImageType::e2D ? vk_src_image->GetDesc().extent.depth : 1)
                            .SetMipmapCount(vk_src_image->GetDesc().mipmap_count),
                        src_layout,
                        vk_src_image->c_copy_src_image_layout
                    });
            }
            if (dst_need_layout_translation) {
                m_image_barriers.emplace_back(ImageBarrierDesc{
                        //TODO:
                        Sync{}, 
                        Sync{vk::PipelineStageFlagBits2::eCopy, vk::AccessFlagBits2::eTransferWrite},
                        vk_dst_image,
                        ImageSubresource{}
                            .SetAspectFlags(desc.dst_subresource.aspect_flags)
                            .SetBaseLayer(0)
                            .SetBaseMipmap(0)
                            .SetLayerCount(vk_dst_image->GetDesc().type == ImageType::e2D ? vk_dst_image->GetDesc().extent.depth : 1)
                            .SetMipmapCount(vk_dst_image->GetDesc().mipmap_count),
                        dst_layout,
                        vk_dst_image->c_copy_dst_image_layout
                    });
            }
            
            InternalBarrier();

            SetImageLayout(vk_src_image, vk_src_image->c_copy_src_image_layout);
            SetImageLayout(vk_dst_image, vk_dst_image->c_copy_dst_image_layout);
        }

        const auto copy =
            vk::ImageCopy{}
                .setSrcSubresource(src_subresource)
                .setDstSubresource(dst_subresource)
                .setSrcOffset({desc.src_offset.x, desc.src_offset.y, desc.src_offset.z})
                .setDstOffset({desc.dst_offset.x, desc.dst_offset.y, desc.dst_offset.z})
                .setExtent({desc.extent.width, desc.extent.height, desc.extent.depth})
                ;

        c_command_buffer.copyImage(
            vk_src_image->GetImage(), vk_src_image->c_copy_src_image_layout, 
            vk_dst_image->GetImage(), vk_dst_image->c_copy_dst_image_layout,
            copy
        );
        return Result::eSuccess;
    }
    Result CommandBuffer::ICopyBufferToImage(const BufferImageCopyDesc &desc) noexcept {
        const auto *vk_buffer = static_cast<const Buffer *>(desc.buffer);
        const auto *vk_image = static_cast<const Image *>(desc.image);
        const auto image_subresource = To_Vk(desc.subresource);

        if (!GetVkDevice.GetVulkanDeviceFeatures().unified_image_layouts) {
            const auto image_layout = GetImageLayout(vk_image);

            const b8 image_need_layout_translation = vk_image->c_copy_dst_image_layout != image_layout;

            if (image_need_layout_translation) {                    
                m_image_barriers.emplace_back(
                        //TODO:
                        Sync{}, 
                        Sync{vk::PipelineStageFlagBits2::eCopy, vk::AccessFlagBits2::eTransferWrite},
                        vk_image,
                        ImageSubresource{}
                            .SetAspectFlags(desc.subresource.aspect_flags)
                            .SetBaseLayer(0)
                            .SetBaseMipmap(0)
                            .SetLayerCount(vk_image->GetDesc().type == ImageType::e2D ? vk_image->GetDesc().extent.depth : 1)
                            .SetMipmapCount(vk_image->GetDesc().mipmap_count),
                        image_layout,
                        vk_image->c_copy_src_image_layout
                );
                InternalBarrier();

                SetImageLayout(vk_image, vk_image->c_copy_dst_image_layout);
            }
        }

        const auto copy =
            vk::BufferImageCopy{}
                .setImageSubresource(image_subresource)
                .setImageOffset({desc.image_offset.x, desc.image_offset.y, desc.image_offset.z})
                .setBufferOffset(desc.buffer_offset)
                .setImageExtent({desc.extent.width, desc.extent.height, desc.extent.depth})
                ;

        c_command_buffer.copyBufferToImage(
            vk_buffer->GetBuffer(),
            vk_image->GetImage(), vk_image->c_copy_dst_image_layout,
            copy
        );
        return Result::eSuccess;
    }
    Result CommandBuffer::ICopyImageToBuffer(const BufferImageCopyDesc &desc) noexcept {
        const auto *vk_buffer = static_cast<const Buffer *>(desc.buffer);
        const auto *vk_image = static_cast<const Image *>(desc.image);
        const auto image_subresource = To_Vk(desc.subresource);

        if (!GetVkDevice.GetVulkanDeviceFeatures().unified_image_layouts) {
            const auto image_layout = GetImageLayout(vk_image);

            const b8 image_need_layout_translation = vk_image->c_copy_src_image_layout != image_layout;

            if (image_need_layout_translation) {
                m_image_barriers.emplace_back(
                        //TODO:
                        Sync{}, 
                        Sync{vk::PipelineStageFlagBits2::eCopy, vk::AccessFlagBits2::eTransferRead},
                        vk_image,
                        ImageSubresource{}
                            .SetAspectFlags(desc.subresource.aspect_flags)
                            .SetBaseLayer(0)
                            .SetBaseMipmap(0)
                            .SetLayerCount(vk_image->GetDesc().type == ImageType::e2D ? vk_image->GetDesc().extent.depth : 1)
                            .SetMipmapCount(vk_image->GetDesc().mipmap_count),
                        image_layout,
                        vk_image->c_copy_src_image_layout
                    );

                InternalBarrier();

                SetImageLayout(vk_image, vk_image->c_copy_src_image_layout);
            }
        }

        const auto copy =
            vk::BufferImageCopy{}
                .setImageSubresource(image_subresource)
                .setImageOffset({desc.image_offset.x, desc.image_offset.y, desc.image_offset.z})
                .setBufferOffset(desc.buffer_offset)
                .setImageExtent({desc.extent.width, desc.extent.height, desc.extent.depth})
                ;

        c_command_buffer.copyImageToBuffer(
            vk_image->GetImage(), vk_image->c_copy_src_image_layout,
            vk_buffer->GetBuffer(),
            copy
        );
        return Result::eSuccess;
    }
    // Copy Queue Commands

    Result CommandBuffer::IBarrier(std::span<const BarrierDesc> barriers) noexcept {
        for (const auto barrier : barriers) {
            const auto *resource = barrier.resource;

            if (barrier.src_access.access.None() && barrier.dst_access.access.None()) continue;

            const auto src_barrier_is_read_only = !b8(barrier.src_access.access & DnmRHI::AccessFlagBit::eAllWrite);
            const auto src_barrier_is_write_only = !b8(barrier.src_access.access & DnmRHI::AccessFlagBit::eAllRead);
            const auto dst_barrier_is_read_only = !b8(barrier.dst_access.access & DnmRHI::AccessFlagBit::eAllWrite);
            const auto dst_barrier_is_write_only = !b8(barrier.dst_access.access & DnmRHI::AccessFlagBit::eAllRead);

            if (src_barrier_is_read_only && dst_barrier_is_read_only)
                continue;

            const b8 is_image = !resource ? false : resource->c_ResourceType == ResourceType::eImage;

            auto src_barrier = To_Vk(barrier.src_access);
            auto dst_barrier = To_Vk(barrier.dst_access);

            if (src_barrier_is_read_only && dst_barrier_is_write_only) {
                src_barrier.access = {};
                dst_barrier.access = {};
            }

            if (resource && resource->c_ResourceType == ResourceType::eImage) {
                const auto *vk_image = static_cast<const Image *>(resource);
                m_image_barriers.emplace_back(
                    src_barrier,
                    dst_barrier,
                    vk_image,
                    static_cast<ImageSubresource>(barrier.subresource),
                    vk_image->c_default_layout,
                    vk_image->c_default_layout
                );
                continue;
            }
            m_memory_barriers.emplace_back(
                src_barrier,
                dst_barrier
            );
        }

        InternalBarrier();
        return Result::eSuccess;
    }

    Result CommandBuffer::IInitImage(std::span<const InitImageDesc> descs) noexcept {
        for (const auto &desc : descs) {
            // TODO: select layout from desc.dst_access_flags
            const auto &vk_image = static_cast<const Vk::Image &>(*desc.image);

            m_image_barriers.emplace_back(
                Sync{},
                To_Vk(desc.access_flags),
                static_cast<const Vk::Image *>(desc.image),
                ImageSubresource{}
                    .SetLayerCount(0)
                    .SetMipmapCount(0)
                    .SetAspectFlags(FormatToVkAspect(vk_image.GetDesc().format)),
                vk_image.IsSwapchainImage() ? vk::ImageLayout::ePresentSrcKHR : vk::ImageLayout::eUndefined,
                vk_image.c_default_layout
            );

            if (vk_image.IsSwapchainImage()) m_image_layouts[&vk_image][0] = vk_image.c_default_layout;
        }

        InternalBarrier();
        return Result::eSuccess;
    }

    Result CommandBuffer::IBeginDebugMarker(std::string_view name, std::array<u8, 4> color) noexcept {
        c_command_buffer.beginDebugUtilsLabelEXT(
            vk::DebugUtilsLabelEXT{}
                .setPLabelName(name.data())
                .setColor({
                    static_cast<float>(color[0]), 
                    static_cast<float>(color[1]), 
                    static_cast<float>(color[2]), 
                    static_cast<float>(color[3])})
        );
        return Result::eSuccess;
    }
    Result CommandBuffer::IEndDebugMarker() noexcept {
        c_command_buffer.endDebugUtilsLabelEXT();
        return Result::eSuccess;
    }

    Result CommandBuffer::IExecuteSecondaryCommandBuffers(std::span<const DnmRHI::CommandBuffer * const> command_buffers) noexcept {
        std::vector<vk::CommandBuffer> vk_command_buffers;
        vk_command_buffers.reserve(command_buffers.size());

        for (const auto *command_buffer : command_buffers)
            vk_command_buffers.emplace_back(static_cast<const Vk::CommandBuffer *>(command_buffer)->GetCommandBuffer());

        c_command_buffer.executeCommands(vk_command_buffers);
        return Result::eSuccess;
    }

    void CommandBuffer::InternalBarrier() {
        for (const auto barrier : m_memory_barriers) {
            m_vk_memory_barriers.emplace_back(
                barrier.src_sync.stage,
                barrier.src_sync.access,
                barrier.dst_sync.stage,
                barrier.dst_sync.access
            );
        }

        for (const auto &barrier : m_image_barriers) {
            m_vk_image_barriers.emplace_back(
                barrier.src_sync.stage,
                barrier.src_sync.access,
                barrier.dst_sync.stage,
                barrier.dst_sync.access,
                barrier.old_layout,
                barrier.new_layout,
                VK_QUEUE_FAMILY_IGNORED,
                VK_QUEUE_FAMILY_IGNORED,
                barrier.image->GetImage(),
                To_Vk(barrier.subresource)
            );
        }

        if (m_vk_memory_barriers.empty() && m_vk_image_barriers.empty()) return;
        
        c_command_buffer.pipelineBarrier2(
            vk::DependencyInfo{}
                .setMemoryBarriers(m_vk_memory_barriers)
                .setImageMemoryBarriers(m_vk_image_barriers)
        );

        m_memory_barriers.clear();
        m_image_barriers.clear();

        m_vk_image_barriers.clear();
        m_vk_memory_barriers.clear();
    }
}