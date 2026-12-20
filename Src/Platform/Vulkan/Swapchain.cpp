#include <DnmRHI/Platform/Vulkan/Swapchain.hpp>
#include <DnmRHI/Utility/Counter.hpp>
#include <DnmRHI/Platform/Vulkan/Image.hpp>

namespace DnmRHI::Vk {
    Swapchain::~Swapchain() noexcept {
        for (auto *image : m_images)
            delete image;

        for (auto i : m_image_acquire_semaphores)
            GetVkDevice.GetDevice().destroy(i, GetVkDevice.GetAllocationCallbacks());

        for (auto i : m_image_available_semaphores)
            GetVkDevice.GetDevice().destroy(i, GetVkDevice.GetAllocationCallbacks());

        if (m_swapchain) GetVkDevice.GetDevice().destroy(m_swapchain, GetVkDevice.GetAllocationCallbacks());
        if (m_surface) GetVkDevice.GetInstance().destroy(m_surface, GetVkDevice.GetAllocationCallbacks());
    }

    SwapchainCapabilities Swapchain::IGetCapabilities() const noexcept {
        const auto surface_capabilities = GetVkDevice.GetPhysicalDevice().getSurfaceCapabilitiesKHR(m_surface).value;
        const auto surface_formats = GetVkDevice.GetPhysicalDevice().getSurfaceFormatsKHR(m_surface).value;
        const auto surface_present_modes = GetVkDevice.GetPhysicalDevice().getSurfacePresentModesKHR(m_surface).value;

        SwapchainCapabilities capabilities{};
        capabilities.min_image_count = surface_capabilities.minImageCount;
        capabilities.max_image_count = surface_capabilities.maxImageCount;
        capabilities.min_extent = {surface_capabilities.minImageExtent.width, surface_capabilities.minImageExtent.height};
        capabilities.max_extent = {surface_capabilities.maxImageExtent.width, surface_capabilities.maxImageExtent.height};

        for (const auto mode : surface_present_modes)
            capabilities.supported_vsync |= Vk_To(mode);

        const auto get_desired = [] (auto &&desired_list, auto &&search_list) noexcept -> auto {
            for (const auto &desired_value : desired_list)
                for (const auto &value : search_list)
                    if (desired_value == value)
                        return true;
            return false;
        };

        constexpr auto desired_surface_formats_for_linear = std::array{
            vk::SurfaceFormatKHR{vk::Format::eR8G8B8A8Unorm, vk::ColorSpaceKHR::eSrgbNonlinear},
            vk::SurfaceFormatKHR{vk::Format::eB8G8R8A8Unorm, vk::ColorSpaceKHR::eSrgbNonlinear},
        };

        constexpr auto desired_surface_formats_for_srgb = std::array{
            vk::SurfaceFormatKHR{vk::Format::eR8G8B8A8Srgb, vk::ColorSpaceKHR::eSrgbNonlinear},
            vk::SurfaceFormatKHR{vk::Format::eB8G8R8A8Srgb, vk::ColorSpaceKHR::eSrgbNonlinear},
        };

        if (get_desired(surface_formats, desired_surface_formats_for_linear))
            capabilities.supported_color_space |= ColorSpaceFlagBit::eLinear;

        if (get_desired(surface_formats, desired_surface_formats_for_srgb))
            capabilities.supported_color_space |= ColorSpaceFlagBit::eSrgb;

        if (surface_capabilities.supportedUsageFlags & vk::ImageUsageFlagBits::eColorAttachment)
            capabilities.supported_image_flags |= ImageFlagBit::eAttachment;
        if (surface_capabilities.supportedUsageFlags & vk::ImageUsageFlagBits::eStorage)
            capabilities.supported_image_flags |= ImageFlagBit::eStorage;
        if (surface_capabilities.supportedUsageFlags & vk::ImageUsageFlagBits::eSampled)
            capabilities.supported_image_flags |= ImageFlagBit::eSampled;
        if (surface_capabilities.supportedUsageFlags & vk::ImageUsageFlagBits::eTransferSrc)
            capabilities.supported_image_flags |= ImageFlagBit::eCopySrc;
        if (surface_capabilities.supportedUsageFlags & vk::ImageUsageFlagBits::eTransferDst)
            capabilities.supported_image_flags |= ImageFlagBit::eCopyDst;

        return capabilities;
    }

    Result Swapchain::IRecreate(const SwapchainSettings &settings) noexcept {
        m_settings = settings;

        const vk::PresentModeKHR present_mode = To_Vk(settings.vsync);

        vk::SurfaceTransformFlagBitsKHR current_transform;

        {
            const auto surface_capabilities = GetVkDevice.GetPhysicalDevice().getSurfaceCapabilitiesKHR(m_surface).value;

            current_transform = surface_capabilities.currentTransform;

            m_image_count = settings.image_count ? settings.image_count : surface_capabilities.minImageCount;

            m_width = settings.extent.width ? settings.extent.width : std::clamp(surface_capabilities.minImageExtent.width, surface_capabilities.maxImageExtent.width, surface_capabilities.currentExtent.width);
            m_height = settings.extent.height ? settings.extent.height : std::clamp(surface_capabilities.minImageExtent.height, surface_capabilities.maxImageExtent.height, surface_capabilities.currentExtent.height);
        }

        vk::ColorSpaceKHR color_space;

        {
		    const auto get_desired = [] (auto &&desired_list, auto &&search_list, auto not_find_value) noexcept -> auto {
				for (const auto &desired_value : desired_list)
					for (const auto &value : search_list)
						if (desired_value == value)
							return value;
				return not_find_value;
			};

            const auto surface_formats = GetVkDevice.GetPhysicalDevice().getSurfaceFormatsKHR(m_surface).value;
            
            constexpr auto desired_surface_formats_for_linear = std::array{
                vk::SurfaceFormatKHR{vk::Format::eR8G8B8A8Unorm, vk::ColorSpaceKHR::eSrgbNonlinear},
                vk::SurfaceFormatKHR{vk::Format::eB8G8R8A8Unorm, vk::ColorSpaceKHR::eSrgbNonlinear},
            };

            constexpr auto desired_surface_formats_for_srgb = std::array{
                vk::SurfaceFormatKHR{vk::Format::eR8G8B8A8Srgb, vk::ColorSpaceKHR::eSrgbNonlinear},
                vk::SurfaceFormatKHR{vk::Format::eB8G8R8A8Srgb, vk::ColorSpaceKHR::eSrgbNonlinear},
            };

            std::span<const vk::SurfaceFormatKHR> desired_surface_formats;
            switch (settings.color_space) {
                case ColorSpaceFlagBit::eLinear: desired_surface_formats = desired_surface_formats_for_linear; break;
                case ColorSpaceFlagBit::eSrgb: desired_surface_formats = desired_surface_formats_for_srgb; break;
                default: assert(false && "un implamented color space"); return Result::eUnknown;
            }

            const auto surface_format = get_desired(
                surface_formats, 
                desired_surface_formats, 
                vk::SurfaceFormatKHR{vk::Format::eUndefined}
                );

            color_space = surface_format.colorSpace;
            m_format = surface_format.format;
        }

        const auto create_info
            = vk::SwapchainCreateInfoKHR{}
                .setMinImageCount(m_image_count)
                .setImageFormat(m_format)
                .setImageColorSpace(color_space)
                .setImageExtent({m_width, m_height})
                .setImageArrayLayers(1)
                .setImageUsage(To_Vk(settings.image_flags, true))
                .setImageSharingMode(vk::SharingMode::eExclusive)
                .setPreTransform(current_transform)
                .setCompositeAlpha(vk::CompositeAlphaFlagBitsKHR::eOpaque)
                .setPresentMode(present_mode)
                .setClipped(true)
                .setSurface(m_surface)
                .setOldSwapchain(m_swapchain)
                ;

        {
            const auto swapchain_or_result = GetVkDevice.GetDevice().createSwapchainKHR(create_info, GetVkDevice.GetAllocationCallbacks());
            if (!swapchain_or_result.has_value()) {
                GetDevice().Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                    std::format("Failed to create swapchain, vk::Result: {}", vk::to_string(swapchain_or_result.result)));
                return Vk_To(swapchain_or_result.result);
            }

            m_swapchain = swapchain_or_result.value;
            if (!c_desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetVkDevice.GetDevice(), m_swapchain, c_desc.name.c_str());
        }

        {
            const auto swapchain_images_or_result = GetVkDevice.GetDevice().getSwapchainImagesKHR(m_swapchain);
            if (!swapchain_images_or_result.has_value()) {
                GetDevice().Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                    std::format("Failed to get swapchain images, vk::Result: {}", vk::to_string(swapchain_images_or_result.result)));
                return Vk_To(swapchain_images_or_result.result);
            }
            m_swapchain_images = swapchain_images_or_result.value;
        }

        m_image_count = m_swapchain_images.size();

        m_images.reserve(m_image_count);

        for (const auto i : Counter(m_image_count)) {
            const auto semaphore_or_result = GetVkDevice.GetDevice().createSemaphore({}, GetVkDevice.GetAllocationCallbacks());

            if (!semaphore_or_result.has_value()) {
                GetDevice().Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                    std::format("Failed to create semaphore, vk::Result: {}", vk::to_string(semaphore_or_result.result)));
                return Vk_To(semaphore_or_result.result);
            }

            m_image_available_semaphores.push_back(
                semaphore_or_result.value
            );

            if (!c_desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetVkDevice.GetDevice(), semaphore_or_result.value, std::format("{} swapchain, {}. image available semaphore", c_desc.name, i).c_str());

            const auto image_desc = ImageDesc{}
                .SetFlags(settings.image_flags)
                .SetFormat(Vk_To(m_format))
                .SetExtent({static_cast<u16>(m_width), static_cast<u16>(m_height), 1})
                .SetMipmapCount(1)
                .SetType(ImageType::e2D)
                .SetFormat(Utility::VkFormatToRHIImageFormat(m_format))
                .SetSampleCount(SampleCountFlagBit::e1);

            m_images.emplace_back(new Vk::Image(
                GetVkDevice,
                image_desc,
                m_swapchain_images[i],
                this,
                i
            ));

            if (!c_desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetVkDevice.GetDevice(), m_swapchain_images[i], std::format("{} swapchain, {}. image", c_desc.name, i).c_str());
        }

        for (const auto i : Counter(c_Frames_In_Flight_Count)) {
            const auto semaphore_or_result = GetVkDevice.GetDevice().createSemaphore({}, GetVkDevice.GetAllocationCallbacks());

            if (!semaphore_or_result.has_value()) {
                GetDevice().Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                    std::format("Failed to create semaphore, vk::Result: {}", vk::to_string(semaphore_or_result.result)));
                return Vk_To(semaphore_or_result.result);
            }

            const auto semaphore = m_image_acquire_semaphores.emplace_back(
                semaphore_or_result.value
            );

            if (!c_desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetVkDevice.GetDevice(), semaphore, std::format("{} swapchain, {}. image acquire semaphore", c_desc.name, i).c_str());
        }

        return ChangeSwapchainImageLayout();
    }

    ResultOr<u32> Swapchain::IAcquireNextImage() noexcept {
        const auto res_or_index = 
            GetVkDevice.GetDevice().acquireNextImageKHR(m_swapchain, UINT64_MAX, 
                m_image_acquire_semaphores[m_frame_index], nullptr);
        
        if (!res_or_index.has_value()) {
            GetDevice().Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to acquire next image, vk::Result: {}", vk::to_string(res_or_index.result)));
            return std::unexpected{Vk_To(res_or_index.result)};
        }
        if (res_or_index.result == vk::Result::eSuboptimalKHR || res_or_index.result == vk::Result::eErrorOutOfDateKHR)
            return std::unexpected{Result::eSwapchainOutOfDate};

        m_vk_image_index = res_or_index.value;
        return m_vk_image_index;
    }

    Result Swapchain::ChangeSwapchainImageLayout() noexcept {
        const vk::Device device = GetVkDevice.GetDevice();
        const auto queue = GetVkDevice.GetGeneralQueue();
        const auto image_count = m_swapchain_images.size();

        const auto acquire_semaphore_or_result = device.createSemaphore({}, GetVkDevice.GetAllocationCallbacks());
        if (!acquire_semaphore_or_result.has_value())
            return Result::eUnknown;

        const auto acquire_semaphore = acquire_semaphore_or_result.value;

        std::vector<vk::Semaphore> present_semaphores;
        present_semaphores.reserve(image_count);
        for (u32 i = 0; i < image_count; ++i) {
            const auto semaphore_or_result = device.createSemaphore({}, GetVkDevice.GetAllocationCallbacks());

            if (!semaphore_or_result.has_value()) {
                GetDevice().Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                    std::format("Failed to create semaphore, vk::Result: {}", vk::to_string(semaphore_or_result.result)));
                return Vk_To(semaphore_or_result.result);
            }

            present_semaphores.push_back(semaphore_or_result.value);
        }

        const auto cmd_pool_or_result = GetVkDevice.GetDevice().createCommandPool(
            vk::CommandPoolCreateInfo(
                vk::CommandPoolCreateFlagBits{}, 
                GetVkDevice.GetQueueFamilyIndex(QueueType::eGeneral)), GetVkDevice.GetAllocationCallbacks());
                
        if (!cmd_pool_or_result.has_value()) {
            GetDevice().Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create command pool, vk::Result: {}", vk::to_string(cmd_pool_or_result.result)));
            return Vk_To(cmd_pool_or_result.result);
        }

        const auto cmd_pool = cmd_pool_or_result.value;

        const auto cmd_buffers_or_result = GetVkDevice.GetDevice().allocateCommandBuffers(
            vk::CommandBufferAllocateInfo(
                cmd_pool, 
                vk::CommandBufferLevel::ePrimary, 
                1));

        if (!cmd_buffers_or_result.has_value()) {
            GetDevice().Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create command buffers, vk::Result: {}", vk::to_string(cmd_buffers_or_result.result)));
            return Vk_To(cmd_buffers_or_result.result);
        }

        const auto cmd_buffer = cmd_buffers_or_result.value[0];

        std::vector<bool> transitioned(image_count, false);
        u32 remaining = image_count;

        while (remaining > 0) {
            auto result = device.waitIdle();

            const auto acquire_result = device.acquireNextImageKHR(
                m_swapchain, UINT64_MAX, acquire_semaphore, nullptr);

            if (acquire_result.result != vk::Result::eSuccess &&
                acquire_result.result != vk::Result::eSuboptimalKHR) {
                break;
            }

            const uint32_t image_index = acquire_result.value;
            const auto image = m_swapchain_images[image_index];

            result = device.resetCommandPool(cmd_pool);
            result = cmd_buffer.begin(
                vk::CommandBufferBeginInfo{}.setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));

            const auto barrier
                = vk::ImageMemoryBarrier{}
                    .setImage(image)
                    .setSrcAccessMask({})
                    .setDstAccessMask({})
                    .setOldLayout(vk::ImageLayout::eUndefined)
                    .setNewLayout(vk::ImageLayout::ePresentSrcKHR)
                    .setSrcQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
                    .setDstQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
                    .setSubresourceRange(
                        vk::ImageSubresourceRange{}
                            .setAspectMask(vk::ImageAspectFlagBits::eColor)
                            .setBaseArrayLayer(0)
                            .setBaseMipLevel(0)
                            .setLayerCount(1)
                            .setLevelCount(1));

            cmd_buffer.pipelineBarrier(
                vk::PipelineStageFlagBits::eAllCommands,
                vk::PipelineStageFlagBits::eBottomOfPipe,
                {}, {}, {}, barrier);
            result = cmd_buffer.end();

            constexpr vk::PipelineStageFlags wait_stage{vk::PipelineStageFlagBits::eAllCommands};

            const auto submit_info
                = vk::SubmitInfo{}
                    .setCommandBuffers(cmd_buffer)
                    .setWaitDstStageMask(wait_stage)
                    .setWaitSemaphores(acquire_semaphore)
                    .setSignalSemaphores(present_semaphores[image_index]);

            result = queue.submit(submit_info);

            const auto present_info
                = vk::PresentInfoKHR{}
                    .setWaitSemaphores(present_semaphores[image_index])
                    .setSwapchains(m_swapchain)
                    .setImageIndices(image_index);

            result = queue.presentKHR(present_info);

            if (!transitioned[image_index]) {
                transitioned[image_index] = true;
                --remaining;
            }
        }

        [[maybe_unused]] const auto _ = device.waitIdle();
        device.destroy(cmd_pool, GetVkDevice.GetAllocationCallbacks());
        device.destroy(acquire_semaphore, GetVkDevice.GetAllocationCallbacks());
        for (const auto semaphore : present_semaphores) {
            device.destroy(semaphore, GetVkDevice.GetAllocationCallbacks());
        }

        return Result::eSuccess;
    }
}