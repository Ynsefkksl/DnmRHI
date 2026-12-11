#pragma once

#include <DnmRHI/Platform/Vulkan/Device.hpp>
#include <DnmRHI/Platform/Vulkan/Swapchain.hpp>
#include <DnmRHI/Image/Image.hpp>

namespace DnmRHI::Vk {
    namespace Utility {
        [[nodiscard]] DnmRHI_Force_Inline constexpr DnmRHI::Format VkFormatToRHIImageFormat(vk::Format format) noexcept {
            switch (format) {
                case vk::Format::eB8G8R8A8Srgb: return DnmRHI::Format::eB8G8R8A8_Srgb;
                case vk::Format::eB8G8R8A8Unorm: return DnmRHI::Format::eB8G8R8A8_Unorm;

                case vk::Format::eR8G8B8A8Srgb: return DnmRHI::Format::eR8G8B8A8_Srgb;
                case vk::Format::eR8G8B8A8Unorm: return DnmRHI::Format::eR8G8B8A8_Unorm;
            default: std::unreachable();
            }
        }

        // TODO: queue flags are necessery use them
        [[nodiscard]] DnmRHI_Force_Inline constexpr auto SelectDefaultLayout(ImageFlags flags, b8 unified_image_layouts) noexcept {
            const auto general_queue = flags.Has(DnmRHI::ImageFlagBit::eGeneralQueue);
            const auto compute_queue = flags.Has(DnmRHI::ImageFlagBit::eComputeQueue);
            const auto copy_queue = flags.Has(DnmRHI::ImageFlagBit::eCopyQueue);

            const auto single_queue = (general_queue + compute_queue + copy_queue) < 2;

            if (flags.Has(ImageFlagBit::eStorage) 
                || unified_image_layouts
                || (!single_queue && (copy_queue && general_queue) || (copy_queue && compute_queue))
            )
                return vk::ImageLayout::eGeneral;
            else if (flags.Has(ImageFlagBit::eSampled))
                return vk::ImageLayout::eReadOnlyOptimal;
            else if (flags.Has(ImageFlagBit::eAttachment))
                return vk::ImageLayout::eAttachmentOptimal;
            else if (flags.Has(ImageFlagBit::eVariableRateShadingAttachment))
                return vk::ImageLayout::eFragmentShadingRateAttachmentOptimalKHR;
            else if (flags.Has(ImageFlagBit::eCopySrc))
                return vk::ImageLayout::eTransferSrcOptimal;
            else if (flags.Has(ImageFlagBit::eCopyDst))
                return vk::ImageLayout::eTransferDstOptimal;
            return vk::ImageLayout::eGeneral;
        }

        [[nodiscard]] DnmRHI_Force_Inline constexpr auto SelectAttachmentLayout(ImageFlags flags, b8 unified_image_layouts) noexcept {
            if (flags.Has(ImageFlagBit::eAttachment)) {
                const auto general_queue = flags.Has(DnmRHI::ImageFlagBit::eGeneralQueue);
                const auto compute_queue = flags.Has(DnmRHI::ImageFlagBit::eComputeQueue);
                const auto copy_queue = flags.Has(DnmRHI::ImageFlagBit::eCopyQueue);

                const auto single_queue = (general_queue + copy_queue) < 2;

                if (flags.Has(ImageFlagBit::eStorage) || unified_image_layouts || (!single_queue && (copy_queue && general_queue) || (copy_queue && compute_queue)))
                    return vk::ImageLayout::eGeneral;
                else
                    return vk::ImageLayout::eAttachmentOptimal;
            }
            return vk::ImageLayout::eUndefined;
        }

        [[nodiscard]] DnmRHI_Force_Inline constexpr auto SelectCopySrcLayout(ImageFlags flags, b8 unified_image_layouts) noexcept {
            if (flags.Has(ImageFlagBit::eCopySrc)) {
                const auto general_queue = flags.Has(DnmRHI::ImageFlagBit::eGeneralQueue);
                const auto compute_queue = flags.Has(DnmRHI::ImageFlagBit::eComputeQueue);
                const auto copy_queue = flags.Has(DnmRHI::ImageFlagBit::eCopyQueue);

                const auto single_queue = (general_queue + compute_queue + copy_queue) < 2;

                if (flags.Has(ImageFlagBit::eStorage) || unified_image_layouts || (!single_queue && (copy_queue && general_queue) || (copy_queue && compute_queue)))
                    return vk::ImageLayout::eGeneral;
                return vk::ImageLayout::eTransferSrcOptimal;
            }
            return vk::ImageLayout::eUndefined;
        }

        [[nodiscard]] DnmRHI_Force_Inline constexpr auto SelectCopyDstLayout(ImageFlags flags, b8 unified_image_layouts) noexcept {
            if (flags.Has(ImageFlagBit::eCopyDst)) {
                const auto general_queue = flags.Has(DnmRHI::ImageFlagBit::eGeneralQueue);
                const auto compute_queue = flags.Has(DnmRHI::ImageFlagBit::eComputeQueue);
                const auto copy_queue = flags.Has(DnmRHI::ImageFlagBit::eCopyQueue);

                const auto single_queue = (general_queue + compute_queue + copy_queue) < 2;

                if (flags.Has(ImageFlagBit::eStorage) || unified_image_layouts || (!single_queue && (copy_queue && general_queue) || (copy_queue && compute_queue)))
                    return vk::ImageLayout::eGeneral;
                return vk::ImageLayout::eTransferDstOptimal;
            }
            return vk::ImageLayout::eUndefined;
        }

        [[nodiscard]] DnmRHI_Force_Inline constexpr auto SelectVariableRateShadingLayout(ImageFlags flags, b8 unified_image_layouts) noexcept {
            if (flags.Has(ImageFlagBit::eVariableRateShadingAttachment)) {
                const auto general_queue = flags.Has(DnmRHI::ImageFlagBit::eGeneralQueue);
                const auto compute_queue = flags.Has(DnmRHI::ImageFlagBit::eComputeQueue);
                const auto copy_queue = flags.Has(DnmRHI::ImageFlagBit::eCopyQueue);

                const auto single_queue = (general_queue + compute_queue + copy_queue) < 2;
                
                if (flags.Has(ImageFlagBit::eStorage) || unified_image_layouts || (!single_queue && (copy_queue && general_queue) || (copy_queue && compute_queue)))
                    return vk::ImageLayout::eGeneral;
                return vk::ImageLayout::eFragmentShadingRateAttachmentOptimalKHR;
            }
            return vk::ImageLayout::eUndefined;
        }
    }

    class Image final : public DnmRHI::Image {
    public:
        explicit Image(Vk::Device &device, const ImageDesc &desc, vk::Image image, VmaAllocation allocation) noexcept
        : DnmRHI::Image(device, desc), 
            m_image(image),
            m_allocation(allocation),
            c_default_layout{Utility::SelectDefaultLayout(desc.flags, GetVkDeviceFeatures.unified_image_layouts)}, 
            c_attachment_image_layout{Utility::SelectAttachmentLayout(desc.flags, GetVkDeviceFeatures.unified_image_layouts)},
            c_read_only_attachment_image_layout{GetVkDeviceFeatures.unified_image_layouts ? vk::ImageLayout::eGeneral : vk::ImageLayout::eReadOnlyOptimal},
            c_copy_src_image_layout{Utility::SelectCopySrcLayout(desc.flags, GetVkDeviceFeatures.unified_image_layouts)},
            c_copy_dst_image_layout{Utility::SelectCopyDstLayout(desc.flags, GetVkDeviceFeatures.unified_image_layouts)},
            c_variable_rate_shading_layout{Utility::SelectVariableRateShadingLayout(desc.flags, GetVkDeviceFeatures.unified_image_layouts)} {}

        // for swapchain
        explicit Image(Vk::Device &device, const ImageDesc &desc, vk::Image image, Swapchain *swapchain, u8 swapchain_image_index) noexcept
        : DnmRHI::Image(device, desc),
            c_default_layout{Utility::SelectDefaultLayout(desc.flags, GetVkDeviceFeatures.unified_image_layouts)}, 
            c_attachment_image_layout{Utility::SelectAttachmentLayout(desc.flags, GetVkDeviceFeatures.unified_image_layouts)},
            c_read_only_attachment_image_layout{GetVkDeviceFeatures.unified_image_layouts ? vk::ImageLayout::eGeneral : vk::ImageLayout::eReadOnlyOptimal},
            c_copy_src_image_layout{Utility::SelectCopySrcLayout(desc.flags, GetVkDeviceFeatures.unified_image_layouts)},
            c_copy_dst_image_layout{Utility::SelectCopyDstLayout(desc.flags, GetVkDeviceFeatures.unified_image_layouts)},
            c_variable_rate_shading_layout{Utility::SelectVariableRateShadingLayout(desc.flags, GetVkDeviceFeatures.unified_image_layouts)},
            c_swapchain(swapchain),
            c_SwapchainImageIndex(swapchain_image_index),
            m_image(image),
            m_allocation(nullptr) {}
        virtual ~Image() noexcept override { 
            if (m_allocation) vmaDestroyImage(GetVkDevice.GetAllocator(), m_image, m_allocation); 
        }

        [[nodiscard]] auto GetImage() const noexcept { return m_image; }
        [[nodiscard]] auto *GetAllocation() const noexcept { return m_allocation; }

        [[nodiscard]] b8 IsSwapchainImage() const noexcept { return c_swapchain; }
        [[nodiscard]] auto *GetSwapchain() const noexcept { return c_swapchain; }
        [[nodiscard]] auto GetSwapchainImageIndex() const noexcept { return c_SwapchainImageIndex; }

        const vk::ImageLayout c_default_layout;
        const vk::ImageLayout c_read_only_attachment_image_layout;
        const vk::ImageLayout c_attachment_image_layout;
        const vk::ImageLayout c_copy_src_image_layout;
        const vk::ImageLayout c_copy_dst_image_layout;
        const vk::ImageLayout c_variable_rate_shading_layout;
    private:
        const vk::Image m_image{};
        const VmaAllocation m_allocation{};

        Swapchain *const c_swapchain{};
        const u8 c_SwapchainImageIndex{};
    };
}