#pragma once

#include <DnmRHI/Common/QueueType.hpp>
#include <DnmRHI/Image/SampleCount.hpp>
#include <DnmRHI/Device/Device.hpp>
#include <DnmRHI/Device/VulkanSettings.hpp>
#include <DnmRHI/Platform/Vulkan/ToVk.hpp>

#define SET_DEBUG_NAME_VK_OBJECT(device, object, debug_name) do { if (VULKAN_HPP_DEFAULT_DISPATCHER.vkSetDebugUtilsObjectNameEXT && debug_name) { [[maybe_unused]] auto _ = device.setDebugUtilsObjectNameEXT( \
    vk::DebugUtilsObjectNameInfoEXT{object.objectType, reinterpret_cast<const uint64_t&>(object), debug_name}); } } while(0);

#define TO_C_PTR(vk_obj) reinterpret_cast<decltype(vk_obj)::NativeType *>(&vk_obj)
#define TO_C_CONST_PTR(vk_obj) reinterpret_cast<const PureType<decltype(vk_obj)>::NativeType *>(&vk_obj)

#define GetVkDevice (static_cast<::DnmRHI::Vk::Device &>(GetDevice()))
#define GetVkDeviceProperties GetVkDevice.GetVulkanDeviceProperties()
#define GetVkDeviceFeatures GetVkDevice.GetVulkanDeviceFeatures()

typedef struct VpFunctions_T *VpFunctions;

namespace DnmRHI::Vk {
    namespace Utility {
        template<typename T = void, typename Dispatcher = std::decay_t<decltype(::vk::detail::defaultDispatchLoaderDynamic)>> 
        [[nodiscard]] auto GetVulkanPhysicalDeviceProperties(vk::PhysicalDevice physical_device, const Dispatcher &dispatcher = VULKAN_HPP_DEFAULT_DISPATCHER) noexcept {
            if constexpr (std::is_same_v<T, void> || std::is_same_v<T, vk::PhysicalDeviceProperties>) {
                return physical_device.getProperties(dispatcher);
            }
            else {
                T properties{};
                vk::PhysicalDeviceProperties2 properties_chain{};
                properties_chain.pNext = &properties;
                physical_device.getProperties2(&properties_chain, dispatcher);
                return properties;
            }
        }
    
        template <typename T, typename Dispatcher = std::decay_t<decltype(::vk::detail::defaultDispatchLoaderDynamic)>> auto GetVulkanPhysicalDeviceFeatures(vk::PhysicalDevice physical_device, const Dispatcher &dispatcher = VULKAN_HPP_DEFAULT_DISPATCHER) noexcept {
            if constexpr (std::is_same_v<T, void> || std::is_same_v<T, vk::PhysicalDeviceFeatures>) {
                return physical_device.getFeatures(dispatcher);
            }
            else {
                T features{};
                vk::PhysicalDeviceFeatures2 features_chain{};
                features_chain.pNext = &features;
                physical_device.getFeatures2(&features_chain, dispatcher);
                return features;
            }
        }
    }

    class DescriptorManager;
    class Image;
    class Buffer;
    class ComputePipeline;
    class GraphicsPipeline;
    class RayTracingPipeline;
    class CommandBuffer;
    class Semaphore;
    class ImageView;

    struct DeviceFeatures {
        b8 win32_surface: 1;
        b8 xcb_surface: 1;
        b8 xlib_surface: 1;
        b8 wayland_surface: 1;
        b8 headless_surface: 1;
        b8 surface_maintenance1: 1;

        b8 descriptor_heap: 1;
        b8 maintenance9: 1;
        b8 pageable_device_local_memory: 1;
        b8 unified_image_layouts: 1;
        b8 input_output_16: 1;
        b8 swapchain_maintenance1: 1;
    };

    struct DeviceProperties {
        std::array<u8, VK_UUID_SIZE> pipeline_cache_uuid;
    };

    class Device final : public DnmRHI::Device {
    public:
        explicit Device(const DeviceInfo &info, DeviceSettings device_settings, const VulkanSettings &settings) noexcept;
        ~Device() noexcept;

        virtual Result IInit() noexcept override;
        virtual Result IWaitIdle() noexcept override;

        [[nodiscard]] virtual ResultOr<const DnmRHI::Buffer *> ICreateBuffer(const BufferDesc &desc) noexcept override;
        [[nodiscard]] virtual ResultOr<const DnmRHI::Image *> ICreateImage(const ImageDesc &desc) noexcept override;
        [[nodiscard]] virtual ResultOr<const DnmRHI::CommandBuffer *> ICreateCommandBuffer(const CommandBufferDesc &desc) noexcept override;
        [[nodiscard]] virtual ResultOr<const DnmRHI::GraphicsPipeline *> ICreateGraphicsPipeline(const GraphicsPipelineDesc &desc) noexcept override;
        [[nodiscard]] virtual ResultOr<const DnmRHI::ComputePipeline *> ICreateComputePipeline(const ComputePipelineDesc &desc) noexcept override;
        [[nodiscard]] virtual ResultOr<const DnmRHI::Semaphore *> ICreateSemaphore(const SemaphoreDesc &desc) noexcept override;
        [[nodiscard]] virtual ResultOr<DnmRHI::Swapchain *> ICreateSwapchain(const SwapchainDesc &desc) noexcept override;
        [[nodiscard]] virtual ResultOr<const DnmRHI::ImageView *> ICreateImageView(const ImageViewDesc &desc) noexcept override;

        virtual Result IWriteUniformBufferDescriptor(u32 index, const DnmRHI::Buffer &buffer, BufferSubresource subresource) noexcept override;
        virtual Result IWriteSampledImageDescriptor(u32 index, const DnmRHI::ImageView &image_view) noexcept override;
        virtual Result IWriteStorageImageDescriptor(u32 index, const DnmRHI::ImageView &image) noexcept override;
        virtual Result IWriteSamplerDescriptor(u32 index, const SamplerDesc &sampler) noexcept override;

        virtual Result ISubmitCommandBuffer(const CommandBufferSubmitDesc &desc) noexcept override;
        virtual Result IWaitSemaphore(const WaitSemaphoreDesc &desc) noexcept override;
        virtual Result IPresent(const PresentDesc &desc) noexcept override;

        virtual u32 IShaderHeaderMagic() const noexcept override { return 0x45869422; }

        [[nodiscard]] auto GetInstance() const noexcept { return m_instance; }
        [[nodiscard]] auto GetPhysicalDevice() const noexcept { return m_physical_device; }
        [[nodiscard]] auto GetDevice() const noexcept { return m_device; }
        [[nodiscard]] auto *GetAllocator() const noexcept { return m_vma_allocator; }
        [[nodiscard]] auto *GetAllocationCallbacks() const noexcept { return m_vk_alloc_callbacks; }

        [[nodiscard]] auto GetQueue(QueueType type) const noexcept {
            return m_queues[static_cast<u32>(type)];
        }

        [[nodiscard]] auto GetQueueFamilyIndex(QueueType type) const noexcept {
            return m_queue_families[static_cast<u32>(type)];
        }

        [[nodiscard]] auto GetGeneralQueue() const noexcept { return GetQueue(QueueType::eGeneral); }
        [[nodiscard]] auto GetComputeQueue() const noexcept { return GetQueue(QueueType::eCompute); }
        [[nodiscard]] auto GetCopyQueue() const noexcept { return GetQueue(QueueType::eCopy); }

        [[nodiscard]] auto GetGeneralQueueFamilyIndex() const noexcept { return GetQueueFamilyIndex(QueueType::eGeneral); }
        [[nodiscard]] auto GetComputeQueueFamilyIndex() const noexcept { return GetQueueFamilyIndex(QueueType::eCompute); }
        [[nodiscard]] auto GetCopyQueueFamilyIndex() const noexcept { return GetQueueFamilyIndex(QueueType::eCopy); }

        [[nodiscard]] auto *GetDescriptorManager() const noexcept { return m_descriptor_manager; }

        [[nodiscard]] auto GetVulkanSettings() const noexcept { return m_vk_settings; }
        [[nodiscard]] auto GetVulkanDeviceProperties() const noexcept { return m_vk_device_properties; }
        [[nodiscard]] auto GetVulkanDeviceFeatures() const noexcept { return m_vk_device_features; }

        template<typename T = void>
        [[nodiscard]] auto GetVulkanPhysicalDeviceProperties() const noexcept {
            return Utility::GetVulkanPhysicalDeviceProperties<T>(m_physical_device);
        }

        template<typename T = void>
        [[nodiscard]] auto GetVulkanPhysicalDeviceFeatures() const noexcept {
            return Utility::GetVulkanPhysicalDeviceFeatures<T>(m_physical_device);
        }
    private:
        Result CreateInstance() noexcept;
        Result CreateDevice() noexcept;
        Result CreateVmaAllocator() noexcept;
        Result CreateDescriptorManager() noexcept;
        Result CreateSlangSession() noexcept;

        vk::detail::DynamicLoader m_dl{};
        vk::Instance m_instance{};
        vk::DebugUtilsMessengerEXT m_debug_messenger{};
        vk::PhysicalDevice m_physical_device{};
        vk::Device m_device{};

        vk::Queue m_queues[static_cast<u32>(QueueType::Count)]{};
        u32 m_queue_families[static_cast<u32>(QueueType::Count)]{};

        VmaAllocator m_vma_allocator{};
        const DescriptorManager *m_descriptor_manager{};

        VulkanSettings m_vk_settings{};
        DeviceFeatures m_vk_device_features{};
        DeviceProperties m_vk_device_properties{};

        vk::AllocationCallbacks *m_vk_alloc_callbacks{};
        VmaDeviceMemoryCallbacks *m_vma_device_alloc_callbacks{};

        friend DnmRHI::Device *CreateVulkanDevice(const DeviceInfo &device_info, DeviceSettings device_settings, const VulkanSettings &vk_settings);
    };
}