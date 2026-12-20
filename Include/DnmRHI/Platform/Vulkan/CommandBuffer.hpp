#pragma once

#include <DnmRHI/CommandBuffer/CommandBuffer.hpp>
#include <DnmRHI/Platform/Vulkan/Device.hpp>
#include <DnmRHI/Platform/Vulkan/ToVk.hpp>
#include <DnmRHI/Platform/Vulkan/Image.hpp>
#include <unordered_map>

namespace DnmRHI::Vk {
    class CommandBuffer final : public DnmRHI::CommandBuffer {
    public:
        explicit CommandBuffer(Vk::Device &device, const CommandBufferDesc &desc, vk::CommandPool command_pool, vk::CommandBuffer command_buffer) noexcept 
            : DnmRHI::CommandBuffer(device, desc), c_command_pool(command_pool), c_command_buffer(command_buffer) {}
        virtual ~CommandBuffer() noexcept override {
            GetVkDevice.GetDevice().destroy(c_command_pool, GetVkDevice.GetAllocationCallbacks());
        }

        virtual Result IBegin(bool one_time_submit) noexcept override;
        virtual Result IEnd() noexcept override;
        virtual Result IReset() noexcept override;

        // General Queue Commands
        virtual Result IBeginRenderPass(const RenderPassDesc &desc) noexcept override;

        virtual Result ISetViewport(std::span<const Viewport> viewport) noexcept override;
        virtual Result ISetScissor(std::span<const Scissor> scissor) noexcept override;
        virtual Result ISetStencilRef(u32 front, u32 back) noexcept override;

        virtual Result IDraw(u32 vertex_count, u32 instance_count, u32 first_vertex, u32 first_instance) noexcept override;
        virtual Result IDrawIndexed(u32 index_count, u32 instance_count, u32 first_index, i32 vertex_offset, u32 first_instance) noexcept override;
        virtual Result IDrawIndirect(const DrawIndirectDesc &desc) noexcept override;
        virtual Result IDrawIndexedIndirect(const DrawIndirectDesc &desc) noexcept override;

        virtual Result IEndRenderPass() noexcept override;
        
        virtual Result IBlitImage(const BlitImageDesc &desc) noexcept override;
        virtual Result IResolveImage(const ResolveImageDesc &desc) noexcept override;
        
        virtual Result IBindIndexBuffer(const DnmRHI::Buffer &buffer, u64 offset, IndexType index_type) noexcept override;
        virtual Result IBindPipeline(const DnmRHI::GraphicsPipeline &pipeline) noexcept override;
        virtual Result IPrepareForPresent(SyncInfo before_sync, const DnmRHI::Image &swapchain_image) noexcept override;

        virtual Result IDispatchMesh(u32 x, u32 y, u32 z) noexcept override;
        virtual Result IDispatchMeshIndirect(const DrawIndirectDesc &desc) noexcept override;
        // General Queue Commands
        
        // Compute Queue Commands
        virtual Result IDispatch(u32 x, u32 y, u32 z) noexcept override;
        virtual Result IDispatchIndirect(const DnmRHI::Buffer &buffer, u32 offset) noexcept override;

        virtual Result IBeginConditionalRendering(const DnmRHI::Buffer &buffer, u32 offset, bool is_inverted) noexcept override;
        virtual Result IEndConditionalRendering() noexcept override;

        virtual Result IPushConstant(const void *data, u32 size, u32 offset) noexcept override;
        virtual Result IBindPipeline(const DnmRHI::ComputePipeline &pipeline) noexcept override;
        // Compute Queue Commands

        // Copy Queue Commands
        virtual Result ICopyBuffer(const BufferCopyDesc &desc) noexcept override;
        virtual Result ICopyImage(const ImageCopyDesc &desc) noexcept override;
        virtual Result ICopyBufferToImage(const BufferImageCopyDesc &desc) noexcept override;
        virtual Result ICopyImageToBuffer(const BufferImageCopyDesc &desc) noexcept override;
        // Copy Queue Commands
        
        virtual Result IBarrier(std::span<const BarrierDesc> barriers) noexcept override;
        virtual Result IInitImage(std::span<const InitImageDesc> descs) noexcept override;

        virtual Result IBeginDebugMarker(std::string_view name, std::array<u8, 4> color) noexcept override;
        virtual Result IEndDebugMarker() noexcept override;

        virtual Result IExecuteSecondaryCommandBuffers(std::span<const DnmRHI::CommandBuffer * const> command_buffers) noexcept override;

        [[nodiscard]] auto GetCommandBuffer() const noexcept { return c_command_buffer; }
        [[nodiscard]] auto GetCommandPool() const noexcept { return c_command_pool; }

        [[nodiscard]] auto GetUsedSwapchainImages() const noexcept { return std::span(m_used_swapchain_images); }
    private:
        vk::ImageLayout GetImageLayout(const DnmRHI::Image *image, bool stencil = false) const noexcept {
            const Vk::Image *vk_image = static_cast<const Vk::Image *>(image);
            if (image->GetDesc().flags.Has(ImageFlagBit::eStorage)) return vk::ImageLayout::eGeneral;
            if (m_image_layouts.contains(vk_image))
                return m_image_layouts.at(vk_image)[stencil];
            return vk_image->c_default_layout;
        }

        void SetImageLayout(const Vk::Image *image, vk::ImageLayout layout, bool stencil = false) noexcept {
            if (image->GetDesc().flags.Has(ImageFlagBit::eStorage)) return;
            m_image_layouts[image][stencil] = layout;
        }

        //TODO: i realy need ImageBarrierDesc and MemoryBarrierDesc, i can use vk versions
        struct ImageBarrierDesc {
            Sync src_sync;
            Sync dst_sync;
            const Vk::Image *image;
            ImageSubresource subresource;
            vk::ImageLayout old_layout;
            vk::ImageLayout new_layout;
        };

        struct MemoryBarrierDesc {
            Sync src_sync;
            Sync dst_sync;
        };

        void InternalBarrier();

        const vk::CommandBuffer c_command_buffer;
        const vk::CommandPool c_command_pool;

        // 1. layout for color/depth, 2. layout for stencil
        std::unordered_map<const Vk::Image *, std::array<vk::ImageLayout, 2>> m_image_layouts;

        struct UsedSwapchainImageInfo {
            Swapchain *swapchain;
            u8 image_index;
        };
        std::vector<UsedSwapchainImageInfo> m_used_swapchain_images;

        // for reduce allocation
        std::vector<ImageBarrierDesc> m_image_barriers;
        std::vector<MemoryBarrierDesc> m_memory_barriers;

        std::vector<vk::ImageMemoryBarrier2> m_vk_image_barriers;
        std::vector<vk::MemoryBarrier2> m_vk_memory_barriers;
    };
};