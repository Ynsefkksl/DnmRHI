#include <DnmRHI/Platform/Vulkan/Device.hpp>
#include <DnmRHI/Platform/Vulkan/ComputePipeline.hpp>
#include <DnmRHI/Platform/Vulkan/GraphicsPipeline.hpp>
#include <DnmRHI/Platform/Vulkan/DescriptorManager.hpp>
#include <DnmRHI/Platform/Vulkan/Semaphore.hpp>
#include <DnmRHI/Platform/Vulkan/CommandBuffer.hpp>
#include <DnmRHI/Common/FormatInfo.hpp>
#include <DnmRHI/Platform/Vulkan/Swapchain.hpp>
#include <DnmRHI/Platform/Vulkan/ImageView.hpp>
#include <DnmRHI/Shader/ByteCodeHeader.hpp>

#include <slang/slang.h>
#include <slang/slang-com-ptr.h>
#include <slang/slang-com-helper.h>

#include <vector>

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

#define ADD_P_NEXT(struct_name) do {struct_name.pNext = p_next; \
			                    p_next = &struct_name;} while(0)

#define FEATURE_MUST_BE_SUPPORTED(feature) if (b8(feature) != true) { is_suitable = false; }
#define PROPERTY_MUST_BE_GTE(property, value) if (property < value) { is_suitable = false; }
#define PROPERTY_MUST_BE_SUPPORTED(property) if (b8(property) != true) { is_suitable = false; }

namespace DnmRHI {
    [[nodiscard]] ResultOr<Device *> CreateVulkanDevice(const DeviceInfo &device_info, DeviceSettings device_settings, const VulkanSettings &vk_settings) noexcept {
        return new (std::nothrow) Vk::Device(device_info, device_settings, vk_settings);
    }

    struct QueryDispatcher {
        constexpr u32 getVkHeaderVersion() const noexcept { return VK_HEADER_VERSION; }

        #define DEFINE_VK_FUNC(name) PFN_##name name
        #define SET_VK_FUNC(name) name = dyn_loader.getProcAddress<PFN_##name>(#name)

        QueryDispatcher(vk::detail::DynamicLoader &dyn_loader) {
            SET_VK_FUNC(vkEnumerateInstanceVersion);
            SET_VK_FUNC(vkEnumerateInstanceExtensionProperties);
            SET_VK_FUNC(vkEnumeratePhysicalDevices);
            SET_VK_FUNC(vkCreateInstance);
            SET_VK_FUNC(vkEnumerateDeviceExtensionProperties);
            SET_VK_FUNC(vkGetPhysicalDeviceMemoryProperties);
            SET_VK_FUNC(vkGetPhysicalDeviceFeatures);
            SET_VK_FUNC(vkGetPhysicalDeviceProperties);
            SET_VK_FUNC(vkGetPhysicalDeviceFeatures2);
            SET_VK_FUNC(vkGetPhysicalDeviceProperties2);
            SET_VK_FUNC(vkDestroyInstance);
        }
        DEFINE_VK_FUNC(vkEnumerateInstanceVersion);
        DEFINE_VK_FUNC(vkEnumerateInstanceExtensionProperties);
        DEFINE_VK_FUNC(vkEnumeratePhysicalDevices);
        DEFINE_VK_FUNC(vkCreateInstance);
        DEFINE_VK_FUNC(vkEnumerateDeviceExtensionProperties);
        DEFINE_VK_FUNC(vkGetPhysicalDeviceMemoryProperties);
        DEFINE_VK_FUNC(vkGetPhysicalDeviceFeatures);
        DEFINE_VK_FUNC(vkGetPhysicalDeviceProperties);
        DEFINE_VK_FUNC(vkGetPhysicalDeviceFeatures2);
        DEFINE_VK_FUNC(vkGetPhysicalDeviceProperties2);
        DEFINE_VK_FUNC(vkDestroyInstance);

        #undef DEFINE_VK_FUNC
        #undef SET_VK_FUNC
    };

    std::vector<DeviceInfo> QuerySupportedVulkanDevices() noexcept {
        vk::detail::DynamicLoader dyn_loader;
        QueryDispatcher query_dispatcher(dyn_loader);

        const auto instance_version = vk::enumerateInstanceVersion(query_dispatcher);
        if (!instance_version.has_value()) return {};
        if (instance_version.value < VK_API_VERSION_1_4) return {};

        const auto extensions = vk::enumerateInstanceExtensionProperties(nullptr, query_dispatcher);

        const auto app_info
            = vk::ApplicationInfo{}
                .setApplicationVersion(VK_MAKE_VERSION(0, 1, 0))
                .setEngineVersion(VK_MAKE_VERSION(0, 1, 0))
                .setApiVersion(VK_API_VERSION_1_4)
                .setPEngineName("DnmEngine")
                .setPApplicationName("query_device_support")
                ;

        const auto instance_create_info
            = vk::InstanceCreateInfo{}
                .setPApplicationInfo(&app_info);

        const auto instance_or_result = vk::createInstance(instance_create_info, nullptr, query_dispatcher);
        if (!instance_or_result.has_value()) return {};
        const auto instance = instance_or_result.value;

        std::vector<DeviceInfo> device_infos;
        const auto devices = instance.enumeratePhysicalDevices(query_dispatcher).value;

        for (const auto device : devices) {
            
            {
                const auto device_extensions = device.enumerateDeviceExtensionProperties(nullptr, query_dispatcher).value;

                const auto check_ext_support = [&device_extensions](const char *extension) {
                    return std::ranges::any_of(device_extensions, [extension](const vk::ExtensionProperties &ext) {
                        return std::strcmp(extension, ext.extensionName) == 0;
                    });
                };
    
                if (!check_ext_support("VK_EXT_conditional_rendering")) continue;
                if (!check_ext_support("VK_KHR_swapchain")) continue;
                if (!check_ext_support("VK_EXT_memory_budget")) continue;
                if (!check_ext_support("VK_EXT_calibrated_timestamps")) continue;
                if (!check_ext_support("VK_EXT_conservative_rasterization")) continue;
                if (!check_ext_support("VK_EXT_descriptor_buffer")) continue;
                if (!check_ext_support("VK_KHR_compute_shader_derivatives")) continue;
                if (!check_ext_support("VK_EXT_mesh_shader")) continue;
                if (!check_ext_support("VK_KHR_ray_query")) continue;
                if (!check_ext_support("VK_KHR_fragment_shading_rate")) continue;
                if (!check_ext_support("VK_KHR_ray_tracing_maintenance1")) continue;
                if (!check_ext_support("VK_KHR_ray_tracing_pipeline")) continue;
                if (!check_ext_support("VK_KHR_acceleration_structure")) continue;
                if (!check_ext_support("VK_KHR_deferred_host_operations")) continue;
                if (!check_ext_support("VK_EXT_mutable_descriptor_type")) continue;
            }

            {
                void *p_next{};
    
                vk::PhysicalDeviceMutableDescriptorTypeFeaturesEXT mutable_descriptor_type_features{};
                ADD_P_NEXT(mutable_descriptor_type_features);
                vk::PhysicalDeviceComputeShaderDerivativesFeaturesKHR compute_shader_derivatives_features{};
                ADD_P_NEXT(compute_shader_derivatives_features);
                vk::PhysicalDeviceRayTracingPipelineFeaturesKHR ray_tracing_pipeline_features{};
                ADD_P_NEXT(ray_tracing_pipeline_features);
                vk::PhysicalDeviceAccelerationStructureFeaturesKHR acceleration_structure_features{};
                ADD_P_NEXT(acceleration_structure_features);
                vk::PhysicalDeviceRayTracingMaintenance1FeaturesKHR ray_tracing_maintenance1_features{};
                ADD_P_NEXT(ray_tracing_maintenance1_features);
                vk::PhysicalDeviceFragmentShadingRateFeaturesKHR fragment_shading_rate_features{};
                ADD_P_NEXT(fragment_shading_rate_features);
                vk::PhysicalDeviceRayQueryFeaturesKHR ray_query_features{};
                ADD_P_NEXT(ray_query_features);
                vk::PhysicalDeviceMeshShaderFeaturesEXT mesh_shader_features{};
                ADD_P_NEXT(mesh_shader_features);
                vk::PhysicalDeviceDescriptorBufferFeaturesEXT descriptor_buffer_features{};
                ADD_P_NEXT(descriptor_buffer_features);
                vk::PhysicalDeviceConditionalRenderingFeaturesEXT conditional_rendering_features{};
                ADD_P_NEXT(conditional_rendering_features);
                vk::PhysicalDeviceVulkan14Features vk14{};
                ADD_P_NEXT(vk14);
                vk::PhysicalDeviceVulkan13Features vk13{};
                ADD_P_NEXT(vk13);
                vk::PhysicalDeviceVulkan12Features vk12{};
                ADD_P_NEXT(vk12);
                vk::PhysicalDeviceVulkan11Features vk11{};
                ADD_P_NEXT(vk11);
                vk::PhysicalDeviceFeatures2 features2{};
                ADD_P_NEXT(features2);
    
                device.getFeatures2(&features2, query_dispatcher);
    
                const auto &features = features2.features;
    
                if (!mutable_descriptor_type_features.mutableDescriptorType) continue;
    
                if (!compute_shader_derivatives_features.computeDerivativeGroupLinear) continue;
                if (!compute_shader_derivatives_features.computeDerivativeGroupQuads) continue;
    
                if (!ray_tracing_pipeline_features.rayTracingPipeline) continue;
                if (!ray_tracing_pipeline_features.rayTracingPipelineTraceRaysIndirect) continue;
    
                if (!acceleration_structure_features.accelerationStructure) continue;
                if (!acceleration_structure_features.descriptorBindingAccelerationStructureUpdateAfterBind) continue;
    
                if (!ray_tracing_maintenance1_features.rayTracingMaintenance1) continue;
                if (!ray_tracing_maintenance1_features.rayTracingPipelineTraceRaysIndirect2) continue;
    
                if (!fragment_shading_rate_features.attachmentFragmentShadingRate) continue;
                if (!fragment_shading_rate_features.pipelineFragmentShadingRate) continue;
                if (!fragment_shading_rate_features.primitiveFragmentShadingRate) continue;
    
                if (!ray_query_features.rayQuery) continue;
    
                if (!mesh_shader_features.meshShader) continue;
                if (!mesh_shader_features.taskShader) continue;
                if (!mesh_shader_features.primitiveFragmentShadingRateMeshShader) continue;
    
                if (!descriptor_buffer_features.descriptorBuffer) continue;
    
                if (!conditional_rendering_features.conditionalRendering) continue;
    
                if (!vk14.maintenance5) continue;
    
                if (!vk13.computeFullSubgroups) continue;
                if (!vk13.dynamicRendering) continue;
                if (!vk13.inlineUniformBlock) continue;
                if (!vk13.maintenance4) continue;
                if (!vk13.pipelineCreationCacheControl) continue;
                if (!vk13.privateData) continue;
                if (!vk13.robustImageAccess) continue;
                if (!vk13.shaderDemoteToHelperInvocation) continue;
                if (!vk13.shaderIntegerDotProduct) continue;
                if (!vk13.shaderTerminateInvocation) continue;
                if (!vk13.shaderZeroInitializeWorkgroupMemory) continue;
                if (!vk13.subgroupSizeControl) continue;
                if (!vk13.synchronization2) continue;
    
                if (!vk12.bufferDeviceAddress) continue;
                if (!vk12.descriptorBindingPartiallyBound) continue;
                if (!vk12.descriptorBindingSampledImageUpdateAfterBind) continue;
                if (!vk12.descriptorBindingUniformBufferUpdateAfterBind) continue;
                if (!vk12.descriptorBindingStorageImageUpdateAfterBind) continue;
                if (!vk12.descriptorBindingUpdateUnusedWhilePending) continue;
                if (!vk12.descriptorBindingVariableDescriptorCount) continue;
                if (!vk12.descriptorIndexing) continue;
                if (!vk12.drawIndirectCount) continue;
                if (!vk12.hostQueryReset) continue;
                if (!vk12.imagelessFramebuffer) continue;
                if (!vk12.runtimeDescriptorArray) continue;
                if (!vk12.scalarBlockLayout) continue;
                if (!vk12.samplerFilterMinmax) continue;
                if (!vk12.samplerMirrorClampToEdge) continue;
                if (!vk12.separateDepthStencilLayouts) continue;
                if (!vk12.shaderInt8) continue;
                if (!vk12.shaderFloat16) continue;
                if (!vk12.shaderOutputLayer) continue;
                if (!vk12.shaderOutputViewportIndex) continue;
                if (!vk12.shaderSampledImageArrayNonUniformIndexing) continue;
                if (!vk12.shaderStorageBufferArrayNonUniformIndexing) continue;
                if (!vk12.shaderStorageImageArrayNonUniformIndexing) continue;
                if (!vk12.shaderUniformBufferArrayNonUniformIndexing) continue;
                if (!vk12.shaderSubgroupExtendedTypes) continue;
                if (!vk12.storageBuffer8BitAccess) continue;
                if (!vk12.subgroupBroadcastDynamicId) continue;
                if (!vk12.timelineSemaphore) continue;
                if (!vk12.uniformBufferStandardLayout) continue;
                if (!vk12.vulkanMemoryModel) continue;
                if (!vk12.vulkanMemoryModelDeviceScope) continue;
    
                if (!vk11.multiview) continue;
                if (!vk11.shaderDrawParameters) continue;
                if (!vk11.variablePointers) continue;
                if (!vk11.variablePointersStorageBuffer) continue;
                if (!vk11.storageBuffer16BitAccess) continue;
                if (!vk11.uniformAndStorageBuffer16BitAccess) continue;
    
                if (!features.vertexPipelineStoresAndAtomics) continue;
                if (!features.fragmentStoresAndAtomics) continue;
                if (!features.multiDrawIndirect) continue;
                if (!features.imageCubeArray) continue;
                if (!features.depthClamp) continue;
                if (!features.depthBiasClamp) continue;
                if (!features.shaderCullDistance) continue;
                if (!features.shaderClipDistance) continue;
                if (!features.independentBlend) continue;
                if (!features.inheritedQueries) continue;
                if (!features.samplerAnisotropy) continue;
                if (!features.sampleRateShading) continue;
                if (!features.textureCompressionBC) continue;
                if (!features.shaderInt16) continue;
                if (!features.geometryShader) continue;
                if (!features.shaderSampledImageArrayDynamicIndexing) continue;
                if (!features.shaderStorageImageArrayDynamicIndexing) continue;
                if (!features.shaderUniformBufferArrayDynamicIndexing) continue;
                if (!features.drawIndirectFirstInstance) continue;
                if (!features.shaderStorageImageWriteWithoutFormat) continue;
                if (!features.multiViewport) continue;
                if (!features.pipelineStatisticsQuery) continue;
                if (!features.fullDrawIndexUint32) continue;
                if (!features.shaderInt64) continue;
            }

            {
                const auto vk12 = Vk::Utility::GetVulkanPhysicalDeviceProperties<vk::PhysicalDeviceVulkan12Properties>(device, query_dispatcher);
                const auto vk11 = Vk::Utility::GetVulkanPhysicalDeviceProperties<vk::PhysicalDeviceVulkan11Properties>(device, query_dispatcher);

                constexpr auto required_operations
                    = vk::SubgroupFeatureFlagBits::eBasic
                    | vk::SubgroupFeatureFlagBits::eVote
                    | vk::SubgroupFeatureFlagBits::eArithmetic
                    | vk::SubgroupFeatureFlagBits::eBallot
                    | vk::SubgroupFeatureFlagBits::eShuffle
                    | vk::SubgroupFeatureFlagBits::eShuffleRelative
                    | vk::SubgroupFeatureFlagBits::eClustered
                    | vk::SubgroupFeatureFlagBits::eQuad
                    ;

                constexpr auto required_stages
                    = vk::ShaderStageFlagBits::eGeometry
                    | vk::ShaderStageFlagBits::eFragment
                    ;

                if ((vk11.subgroupSupportedOperations & required_operations) != required_operations) continue;
                if ((vk11.subgroupSupportedStages & required_stages) != required_stages) continue;

                if (vk12.maxPerStageDescriptorUpdateAfterBindStorageImages < 400'000) continue;
                if (vk12.maxPerStageDescriptorUpdateAfterBindSampledImages < 400'000) continue;
                if (vk12.maxPerStageDescriptorUpdateAfterBindSamplers < 2'000) continue;
                if (vk12.maxPerStageDescriptorUpdateAfterBindUniformBuffers < 400'000) continue;
            }

            // collect device info
            {
                const auto vk13 = Vk::Utility::GetVulkanPhysicalDeviceProperties<vk::PhysicalDeviceVulkan13Properties>(device, query_dispatcher);
                const auto vk12 = Vk::Utility::GetVulkanPhysicalDeviceProperties<vk::PhysicalDeviceVulkan12Properties>(device, query_dispatcher);
                const auto vk11 = Vk::Utility::GetVulkanPhysicalDeviceProperties<vk::PhysicalDeviceVulkan11Properties>(device, query_dispatcher);
                const auto properties = Vk::Utility::GetVulkanPhysicalDeviceProperties<vk::PhysicalDeviceProperties>(device, query_dispatcher);

                DeviceInfo device_info{};
                device_info.api = GraphicsApi::eVulkan;

                // DeviceProperties
                {
                    device_info.device_uuid = vk11.deviceUUID;
                    device_info.driver_uuid = vk11.driverUUID;
                    device_info.properties.name = properties.deviceName.data();
    
                    switch (properties.vendorID) {
                        case 0x10DE: device_info.properties.vendor = GpuVendor::eNvidia; break;
                        case 0x1002: device_info.properties.vendor = GpuVendor::eAmd; break;
                        case 0x8086: device_info.properties.vendor = GpuVendor::eIntel; break;
                        case 0x5143: device_info.properties.vendor = GpuVendor::eQualcomm; break;
                        default: device_info.properties.vendor = GpuVendor::eUnknown; break;
                    }
    
                    device_info.properties.subgroup_size = vk11.subgroupSize;
                    device_info.properties.min_subgroup_size = vk13.minSubgroupSize;
                    device_info.properties.max_subgroup_size = vk13.maxSubgroupSize;
    
                    const vk::SampleCountFlags supported_samples = properties.limits.framebufferColorSampleCounts;
    
                    device_info.properties.sample_counts |= ((supported_samples & vk::SampleCountFlagBits::e1) != vk::SampleCountFlagBits::e1) ? SampleCountFlagBit::e1 : SampleCountFlagBit{0};
                    device_info.properties.sample_counts |= ((supported_samples & vk::SampleCountFlagBits::e2) != vk::SampleCountFlagBits::e2) ? SampleCountFlagBit::e2 : SampleCountFlagBit{0};
                    device_info.properties.sample_counts |= ((supported_samples & vk::SampleCountFlagBits::e4) != vk::SampleCountFlagBits::e4) ? SampleCountFlagBit::e4 : SampleCountFlagBit{0};
                    device_info.properties.sample_counts |= ((supported_samples & vk::SampleCountFlagBits::e8) != vk::SampleCountFlagBits::e8) ? SampleCountFlagBit::e8 : SampleCountFlagBit{0};
                    device_info.properties.sample_counts |= ((supported_samples & vk::SampleCountFlagBits::e16) != vk::SampleCountFlagBits::e16) ? SampleCountFlagBit::e16 : SampleCountFlagBit{0};
                }

                // DeviceFeatures
                {
                    switch (properties.deviceType) {
                        case vk::PhysicalDeviceType::eOther: device_info.features.device_type = DeviceType::eUnknown; break;
                        case vk::PhysicalDeviceType::eIntegratedGpu: device_info.features.device_type = DeviceType::eIntegred; break;
                        case vk::PhysicalDeviceType::eDiscreteGpu: device_info.features.device_type = DeviceType::eDiscrete; break;
                        case vk::PhysicalDeviceType::eVirtualGpu: device_info.features.device_type = DeviceType::eVirtual; break;
                        case vk::PhysicalDeviceType::eCpu: device_info.features.device_type = DeviceType::eCpu; break;
                    }

                    if (device_info.features.device_type == DeviceType::eDiscrete) {
                        const auto memory_properties = device.getMemoryProperties(query_dispatcher);
                        for (const auto mem_type : memory_properties.memoryTypes)
                            if (mem_type.propertyFlags & vk::MemoryPropertyFlagBits::eDeviceLocal | vk::MemoryPropertyFlagBits::eHostVisible)
                                device_info.features.has_rebar |= (memory_properties.memoryHeaps[mem_type.heapIndex].size > 1 << 30); // 1GB
                    }

                    const auto extensions = device.enumerateDeviceExtensionProperties(nullptr, query_dispatcher).value;
                    const auto check_ext_support = [&extensions](const char *extension) {
                        return std::ranges::any_of(extensions, [extension](const vk::ExtensionProperties &ext) {
                            return std::strcmp(extension, ext.extensionName) == 0;
                        });
                    };

                    device_info.features.mesh_and_task_shader_derivatives 
                        = Vk::Utility::GetVulkanPhysicalDeviceProperties<vk::PhysicalDeviceComputeShaderDerivativesPropertiesKHR>(device, query_dispatcher)
                            .meshAndTaskShaderDerivatives;
                    
                    device_info.features.shader_stencil_export
                        = check_ext_support("VK_EXT_shader_stencil_export");

                    device_info.features.ray_tracing_invocation_reorder
                        = check_ext_support("VK_KHR_ray_tracing_invocation_reorder")
                        && Vk::Utility::GetVulkanPhysicalDeviceFeatures<vk::PhysicalDeviceRayTracingInvocationReorderFeaturesEXT>(device, query_dispatcher)
                            .rayTracingInvocationReorder
                        ;

                    device_info.features.opacity_micromap
                        = check_ext_support("VK_EXT_opacity_micromap")
                        && Vk::Utility::GetVulkanPhysicalDeviceFeatures<vk::PhysicalDeviceOpacityMicromapFeaturesEXT>(device, query_dispatcher)
                            .micromap
                        ;
                }

                device_infos.push_back(device_info);
            }
        }

        instance.destroy(nullptr, query_dispatcher);
        return device_infos;
    }
}

namespace DnmRHI::Vk {
    static VKAPI_ATTR vk::Bool32 VKAPI_CALL DebugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT message_severity,
                                vk::DebugUtilsMessageTypeFlagsEXT message_types,
                                const vk::DebugUtilsMessengerCallbackDataEXT *callback_data,
                                void *user_data) {
        constexpr auto unnecessary_messages = std::array{306759332, 2132353751, 2132353751, -2030147807, 601872502, 615892639, 1734198062};
        for (const i32 i : unnecessary_messages)
            if (callback_data->messageIdNumber == i) return vk::False;

        if (user_data) {
            MessageSeverity severity{};

            if (message_severity & vk::DebugUtilsMessageSeverityFlagBitsEXT::eError)
                severity = MessageSeverity::eError;
            else if (message_severity & vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning)
                severity = MessageSeverity::eWarning;
            else
                severity = MessageSeverity::eInfo;

            const auto &callback = *reinterpret_cast<DebugCallbackFn *>(user_data);
            callback(severity, MessageCategory::eGraphicsBackend, static_cast<MessageID>(callback_data->messageIdNumber), callback_data->pMessage);
        }
        return vk::False;
    }

    Device::Device(const DeviceInfo &info, DeviceSettings device_settings, const VulkanSettings &settings) noexcept
    : DnmRHI::Device(info, device_settings), m_vk_settings(settings) {
        if (settings.allocation_callbacks)
            m_vk_alloc_callbacks = new vk::AllocationCallbacks(*reinterpret_cast<vk::AllocationCallbacks *>(settings.allocation_callbacks));

        if (settings.vma_device_memory_callbacks)
            m_vma_device_alloc_callbacks = new VmaDeviceMemoryCallbacks(*reinterpret_cast<VmaDeviceMemoryCallbacks *>(settings.vma_device_memory_callbacks));
    }

    Device::~Device() noexcept {
        if (m_device) [[maybe_unused]] auto _ = GetDevice().waitIdle();

        if (m_descriptor_manager) delete m_descriptor_manager;
        if (m_vma_allocator) vmaDestroyAllocator(m_vma_allocator);
        if (m_debug_messenger) m_instance.destroy(m_debug_messenger, GetAllocationCallbacks());
        if (m_device) m_device.destroy(GetAllocationCallbacks());

        if (m_instance) m_instance.destroy(GetAllocationCallbacks());

        delete m_vk_alloc_callbacks;
        delete m_vma_device_alloc_callbacks;
    }

    Result Device::IInit() noexcept {
        VULKAN_HPP_DEFAULT_DISPATCHER.init(m_dl.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr"));

        Result result;
        result = CreateInstance();
        if (result != Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID(0), "Failed to create vulkan instance");
            return result;
        }
        result = CreateDevice();
        if (result != Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID(0), "Failed to create vulkan device");
            return result;
        }
        result = CreateVmaAllocator();
        if (result != Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID(0), "Failed to create vma allocator");
            return result;
        }
        result = CreateDescriptorManager();
        if (result != Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID(0), "Failed to create descriptor manager");
            return result;
        }
        result = CreateSlangSession();
        if (result != Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID(0), "Failed to create slang session");
            return result;
        }

        return Result::eSuccess;
    }

    Result Device::IWaitIdle() noexcept {
        const auto result = GetDevice().waitIdle();
        if (result != vk::Result::eSuccess)
            return Vk_To(result);
        return Result::eSuccess;
    }

    Result Device::CreateInstance() noexcept {
        std::vector<const char *> extensions{
            VK_KHR_SURFACE_EXTENSION_NAME,
            "VK_KHR_get_surface_capabilities2"
        };
        std::vector<const char *> layers;

        if (m_settings.api_validation_layer) {
            extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            layers.push_back("VK_LAYER_KHRONOS_validation");
        }

        {
            const auto optional_extensions = std::array{
                "VK_EXT_headless_surface",
                "VK_KHR_win32_surface",
                "VK_KHR_wayland_surface",
                "VK_KHR_xcb_surface",
                "VK_KHR_xlib_surface",
                "VK_KHR_surface_maintenance1",
            };
            const auto available_extensions = vk::enumerateInstanceExtensionProperties().value;
            for (const auto &extension : optional_extensions) {
                const auto extension_name = std::string(extension);
                if (std::ranges::any_of(available_extensions, 
                    [extension_name](const auto &e) { 
                        return strcmp(extension_name.c_str(), e.extensionName) == 0; }))
                    extensions.push_back(extension);
            }
        }

        const auto exists = [&extensions](const char *extension) {
            return std::ranges::any_of(extensions, 
                [extension](const auto &e) { 
                    return strcmp(extension, e) == 0; });
        };

        m_vk_device_features.headless_surface = exists("VK_EXT_headless_surface");
        m_vk_device_features.win32_surface = exists("VK_KHR_win32_surface");
        m_vk_device_features.wayland_surface = exists("VK_KHR_wayland_surface");
        m_vk_device_features.xcb_surface = exists("VK_KHR_xcb_surface");
        m_vk_device_features.xlib_surface = exists("VK_KHR_xlib_surface");
        m_vk_device_features.surface_maintenance1 = exists("VK_KHR_surface_maintenance1");

        const auto app_info
            = vk::ApplicationInfo{}
                .setApplicationVersion(VK_MAKE_VERSION(0, 1, 0))
                .setEngineVersion(VK_MAKE_VERSION(0, 1, 0))
                .setApiVersion(VK_API_VERSION_1_4)
                .setPEngineName("DnmEngine")
                .setPApplicationName("SomeGame")
                ;

        auto enabled_features = std::vector{
            // TODO: my gpu crached when best practices enabled(and validation layer)
            // vk::ValidationFeatureEnableEXT::eBestPractices,
            vk::ValidationFeatureEnableEXT::eSynchronizationValidation,
            vk::ValidationFeatureEnableEXT::eDebugPrintf,
        };

        if (m_settings.gpu_assisted_validaiton) {
            enabled_features.push_back(vk::ValidationFeatureEnableEXT::eGpuAssisted);
            enabled_features.push_back(vk::ValidationFeatureEnableEXT::eGpuAssistedReserveBindingSlot);
        }

        const auto validataion_features
            = vk::ValidationFeaturesEXT{}.setEnabledValidationFeatures(enabled_features);

        const auto debug_create_info
            = vk::DebugUtilsMessengerCreateInfoEXT{}
                .setMessageSeverity(
                vk::DebugUtilsMessageSeverityFlagBitsEXT::eError
                                | vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning
                            )
                .setMessageType(vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral
                                            | vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation
                                            | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance
                                        )
                .setPfnUserCallback(
                    m_vk_settings.debug_callback_func ? (vk::PFN_DebugUtilsMessengerCallbackEXT)m_vk_settings.debug_callback_func
                        : (vk::PFN_DebugUtilsMessengerCallbackEXT)DebugCallback)
                .setPUserData(m_vk_settings.debug_callback_func ? m_vk_settings.user_data_for_callaback_func : (m_settings.debug_callback ? reinterpret_cast<void *>(&m_settings.debug_callback) : nullptr))
                .setPNext(m_settings.api_validation_layer ? &validataion_features : nullptr)
                ;

        const auto instance_create_info
            = vk::InstanceCreateInfo{}
                .setPEnabledExtensionNames(extensions)
                .setPEnabledLayerNames(layers)
                .setPApplicationInfo(&app_info)
                .setPNext(&debug_create_info)
                ;

        const auto instance_or_res = vk::createInstance(instance_create_info, GetAllocationCallbacks());
        if (instance_or_res.result != vk::Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID{0}, "Failed to create instance");
            return Vk_To(instance_or_res.result);
        }
        m_instance = instance_or_res.value;

        VULKAN_HPP_DEFAULT_DISPATCHER.init(m_instance);

        if (GetSettings().api_validation_layer) {
            const auto debug_messenger_or_res = m_instance.createDebugUtilsMessengerEXT(debug_create_info, GetAllocationCallbacks());
            if (debug_messenger_or_res.result != vk::Result::eSuccess) {
                Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID{0}, "Failed to create debug messenger");
                return Vk_To(debug_messenger_or_res.result);
            }
            m_debug_messenger = debug_messenger_or_res.value;
        }
        return Result::eSuccess;
    }

    Result Device::CreateDevice() noexcept {
        for (const auto device : m_instance.enumeratePhysicalDevices().value) {
            const auto vk11 = Utility::GetVulkanPhysicalDeviceProperties<vk::PhysicalDeviceVulkan11Properties>(device);
            if (vk11.deviceUUID == m_device_info.device_uuid) {
                m_physical_device = device;
                break;
            }
        }

        if (m_physical_device == VK_NULL_HANDLE) return Result::eUnknown;

        {
            //?
            m_vk_device_properties.pipeline_cache_uuid = GetVulkanPhysicalDeviceProperties().pipelineCacheUUID;
        }

        const float queue_priorities = 1.f;

        auto general_queue_create_info
            = vk::DeviceQueueCreateInfo{}
                .setPQueuePriorities(&queue_priorities)
                .setQueueCount(1)
                .setQueueFamilyIndex(0) // vk::DeviceQueueCreateFlagBits::eInternallySynchronizedKHR
                ;

        auto compute_queue_create_info
                = vk::DeviceQueueCreateInfo{}
                .setPQueuePriorities(&queue_priorities)
                .setQueueCount(1)
                .setQueueFamilyIndex(0) // vk::DeviceQueueCreateFlagBits::eInternallySynchronizedKHR
                ;

        auto copy_queue_create_info
                = vk::DeviceQueueCreateInfo{}
                .setPQueuePriorities(&queue_priorities)
                .setQueueCount(1)
                .setQueueFamilyIndex(0) // vk::DeviceQueueCreateFlagBits::eInternallySynchronizedKHR
                ;

        {
            m_queue_families[static_cast<u32>(QueueType::eGeneral)] = -1;
            m_queue_families[static_cast<u32>(QueueType::eCompute)] = -1;
            m_queue_families[static_cast<u32>(QueueType::eCopy)] = -1;

            u32 general_queue_count{};
            u32 compute_queue_count{};

            u32 family_index{};
            for (const auto queue_family : m_physical_device.getQueueFamilyProperties2()) {
                const auto count = queue_family.queueFamilyProperties.queueCount;
                const auto flags = queue_family.queueFamilyProperties.queueFlags;

                if (flags & vk::QueueFlagBits::eGraphics) {
                    m_queue_families[static_cast<u32>(QueueType::eGeneral)] = family_index;
                    general_queue_count = count;
                }
                else if (flags & vk::QueueFlagBits::eCompute) {
                    m_queue_families[static_cast<u32>(QueueType::eCompute)] = family_index;
                    compute_queue_count = count;
                }
                else if (flags & vk::QueueFlagBits::eTransfer
					&& !(flags & vk::QueueFlagBits::eVideoEncodeKHR)
					&& !(flags & vk::QueueFlagBits::eVideoDecodeKHR)
					&& !(flags & vk::QueueFlagBits::eOpticalFlowNV)
					) {
                    m_queue_families[static_cast<u32>(QueueType::eCopy)] = family_index;
                }
                ++family_index;
            }

            general_queue_create_info
                .setQueueFamilyIndex(m_queue_families[static_cast<u32>(QueueType::eGeneral)])
                .setQueueCount(1)
                ;

            compute_queue_create_info
                .setQueueFamilyIndex(m_queue_families[static_cast<u32>(QueueType::eCompute)])
                .setQueueCount(1)
                ;

            copy_queue_create_info
                .setQueueFamilyIndex(m_queue_families[static_cast<u32>(QueueType::eCopy)])
                .setQueueCount(1)
                ;


            if (m_queue_families[static_cast<u32>(QueueType::eCompute)] == -1) {
                m_queue_families[static_cast<u32>(QueueType::eCompute)] = m_queue_families[static_cast<u32>(QueueType::eGeneral)];

				if (general_queue_count > 1) ++general_queue_create_info.queueCount;

				compute_queue_create_info.queueCount = 0;
			}

			if (m_queue_families[static_cast<u32>(QueueType::eCopy)] == -1) {
				const b8 use_compute_queue = compute_queue_create_info.queueCount != 0;
					m_queue_families[static_cast<u32>(QueueType::eCopy)] =
						use_compute_queue ? m_queue_families[static_cast<u32>(QueueType::eCompute)] : m_queue_families[static_cast<u32>(QueueType::eGeneral)];

				if (use_compute_queue && compute_queue_count > 1) ++compute_queue_create_info.queueCount;
				else if (!use_compute_queue && general_queue_count > 1) ++general_queue_create_info.queueCount;

				copy_queue_create_info.queueCount = 0;
			}
        }

        std::vector<vk::DeviceQueueCreateInfo> queues;

        queues.push_back(general_queue_create_info);
        if (compute_queue_create_info.queueCount) queues.push_back(compute_queue_create_info);
        if (copy_queue_create_info.queueCount) queues.push_back(copy_queue_create_info);

        const auto available_extensions = m_physical_device.enumerateDeviceExtensionProperties().value;

        std::vector<const char *> extensions{
            "VK_EXT_conditional_rendering",
            "VK_KHR_swapchain",
            "VK_EXT_memory_budget",
            "VK_EXT_calibrated_timestamps",
            "VK_EXT_conservative_rasterization",
            "VK_EXT_descriptor_buffer",
            "VK_KHR_compute_shader_derivatives",
            "VK_EXT_mesh_shader",
            "VK_KHR_ray_query",
            "VK_KHR_fragment_shading_rate",
            "VK_KHR_ray_tracing_maintenance1",
            "VK_KHR_ray_tracing_pipeline",
            "VK_KHR_acceleration_structure",
            "VK_KHR_deferred_host_operations",
            "VK_EXT_mutable_descriptor_type"
        };

        //TODO: rename
        const auto has_extension = [&available_extensions, &extensions](const char *extension) {
            return std::ranges::any_of(available_extensions, 
                [extension, &extensions](const auto &e) { 
                    const auto result = strcmp(extension, e.extensionName) == 0;
                    if (result) extensions.push_back(extension);
                    return result;
                });
        };

        void *p_next{};

        vk::PhysicalDeviceOpacityMicromapFeaturesEXT opacity_micromap_features{};
        if (has_extension("VK_EXT_opacity_micromap")) {
            ADD_P_NEXT(opacity_micromap_features);
        }

        vk::PhysicalDeviceRayTracingInvocationReorderFeaturesEXT ray_tracing_invocation_reorder_features{};
        if (has_extension("VK_EXT_ray_tracing_invocation_reorder")) {
            ADD_P_NEXT(ray_tracing_invocation_reorder_features);
        }

        vk::PhysicalDeviceSwapchainMaintenance1FeaturesKHR swapchain_maintenance1_features{};
        if (has_extension("VK_KHR_swapchain_maintenance1")) {
            ADD_P_NEXT(swapchain_maintenance1_features);
        }

        has_extension("VK_EXT_shader_stencil_export");

        vk::PhysicalDeviceUnifiedImageLayoutsFeaturesKHR unified_image_layouts_features{};
        if (has_extension("VK_KHR_unified_image_layouts")) {
            ADD_P_NEXT(unified_image_layouts_features);
        }

        vk::PhysicalDevicePageableDeviceLocalMemoryFeaturesEXT pageable_device_memory_features{};
        vk::PhysicalDeviceMemoryPriorityFeaturesEXT memory_priority_features{};
        if (has_extension("VK_EXT_pageable_device_local_memory") && has_extension("VK_EXT_memory_priority")) {
            ADD_P_NEXT(pageable_device_memory_features);
            ADD_P_NEXT(memory_priority_features);
        }

        vk::PhysicalDeviceDescriptorHeapFeaturesEXT descriptor_heap_features{};
        vk::PhysicalDeviceShaderUntypedPointersFeaturesKHR shader_untyped_pointer_features{};
        if (has_extension("VK_EXT_descriptor_heap") && has_extension("VK_KHR_shader_untyped_pointers")) {
            ADD_P_NEXT(descriptor_heap_features);
            ADD_P_NEXT(shader_untyped_pointer_features);
        }

        vk::PhysicalDeviceMutableDescriptorTypeFeaturesEXT mutable_descriptor_type_features{};
        ADD_P_NEXT(mutable_descriptor_type_features);
        vk::PhysicalDeviceComputeShaderDerivativesFeaturesKHR compute_shader_derivatives_features{};
        ADD_P_NEXT(compute_shader_derivatives_features);
        vk::PhysicalDeviceRayTracingPipelineFeaturesKHR ray_tracing_pipeline_features{};
        ADD_P_NEXT(ray_tracing_pipeline_features);
        vk::PhysicalDeviceAccelerationStructureFeaturesKHR acceleration_structure_features{};
        ADD_P_NEXT(acceleration_structure_features);
        vk::PhysicalDeviceRayTracingMaintenance1FeaturesKHR ray_tracing_maintenance1_features{};
        ADD_P_NEXT(ray_tracing_maintenance1_features);
        vk::PhysicalDeviceFragmentShadingRateFeaturesKHR fragment_shading_rate_features{};
        ADD_P_NEXT(fragment_shading_rate_features);
        vk::PhysicalDeviceRayQueryFeaturesKHR ray_query_features{};
        ADD_P_NEXT(ray_query_features);
        vk::PhysicalDeviceMeshShaderFeaturesEXT mesh_shader_features{};
        ADD_P_NEXT(mesh_shader_features);
        vk::PhysicalDeviceDescriptorBufferFeaturesEXT descriptor_buffer_features{};
        ADD_P_NEXT(descriptor_buffer_features);
        vk::PhysicalDeviceConditionalRenderingFeaturesEXT conditional_rendering_features{};
        ADD_P_NEXT(conditional_rendering_features);
        vk::PhysicalDeviceVulkan14Features vk14{};
        ADD_P_NEXT(vk14);
        vk::PhysicalDeviceVulkan13Features vk13{};
        ADD_P_NEXT(vk13);
        vk::PhysicalDeviceVulkan12Features vk12{};
        ADD_P_NEXT(vk12);
        vk::PhysicalDeviceVulkan11Features vk11{};
        ADD_P_NEXT(vk11);
        vk::PhysicalDeviceFeatures2 features2{};
        ADD_P_NEXT(features2);

        opacity_micromap_features.micromap = true;

        ray_tracing_invocation_reorder_features.rayTracingInvocationReorder = true;

        swapchain_maintenance1_features.swapchainMaintenance1 = true;

        unified_image_layouts_features.unifiedImageLayouts = true;

        pageable_device_memory_features.pageableDeviceLocalMemory = true;
        memory_priority_features.memoryPriority = true;

        descriptor_heap_features.descriptorHeap = true;
        shader_untyped_pointer_features.shaderUntypedPointers = true;

        mutable_descriptor_type_features.mutableDescriptorType = true;

        compute_shader_derivatives_features.computeDerivativeGroupLinear = true;
        compute_shader_derivatives_features.computeDerivativeGroupQuads = true;

        ray_tracing_pipeline_features.rayTracingPipeline = true;
        ray_tracing_pipeline_features.rayTracingPipelineTraceRaysIndirect = true;

        acceleration_structure_features.accelerationStructure = true;
        acceleration_structure_features.descriptorBindingAccelerationStructureUpdateAfterBind = true;

        ray_tracing_maintenance1_features.rayTracingMaintenance1 = true;
        ray_tracing_maintenance1_features.rayTracingPipelineTraceRaysIndirect2 = true;

        fragment_shading_rate_features.attachmentFragmentShadingRate = true;
        fragment_shading_rate_features.pipelineFragmentShadingRate = true;
        fragment_shading_rate_features.primitiveFragmentShadingRate = true;

        ray_query_features.rayQuery = true;

        mesh_shader_features.meshShader = true;
        mesh_shader_features.taskShader = true;
        mesh_shader_features.primitiveFragmentShadingRateMeshShader = true;

        descriptor_buffer_features.descriptorBuffer = true;

        conditional_rendering_features.conditionalRendering = true;

        vk14.maintenance5 = true;

        vk13.computeFullSubgroups = true;
        vk13.dynamicRendering = true;
        vk13.inlineUniformBlock = true;
        vk13.maintenance4 = true;
        vk13.pipelineCreationCacheControl = true;
        vk13.privateData = true;
        vk13.robustImageAccess = true;
        vk13.shaderDemoteToHelperInvocation = true;
        vk13.shaderIntegerDotProduct = true;
        vk13.shaderTerminateInvocation = true;
        vk13.shaderZeroInitializeWorkgroupMemory = true;
        vk13.subgroupSizeControl = true;
        vk13.synchronization2 = true;

        vk12.bufferDeviceAddress = true;
        vk12.descriptorBindingPartiallyBound = true;
        vk12.descriptorBindingSampledImageUpdateAfterBind = true;
        vk12.descriptorBindingUniformBufferUpdateAfterBind = true;
        vk12.descriptorBindingStorageImageUpdateAfterBind = true;
        vk12.descriptorBindingUpdateUnusedWhilePending = true;
        vk12.descriptorBindingVariableDescriptorCount = true;
        vk12.descriptorIndexing = true;
        vk12.drawIndirectCount = true;
        vk12.hostQueryReset = true;
        vk12.imagelessFramebuffer = true;
        vk12.runtimeDescriptorArray = true;
        vk12.scalarBlockLayout = true;
        vk12.samplerFilterMinmax = true;
        vk12.samplerMirrorClampToEdge = true;
        vk12.separateDepthStencilLayouts = true;
        vk12.shaderInt8 = true;
        vk12.shaderFloat16 = true;
        vk12.shaderOutputLayer = true;
        vk12.shaderOutputViewportIndex = true;
        vk12.shaderSampledImageArrayNonUniformIndexing = true;
        vk12.shaderStorageBufferArrayNonUniformIndexing = true;
        vk12.shaderStorageImageArrayNonUniformIndexing = true;
        vk12.shaderUniformBufferArrayNonUniformIndexing = true;
        vk12.shaderSubgroupExtendedTypes = true;
        vk12.storageBuffer8BitAccess = true;
        vk12.subgroupBroadcastDynamicId = true;
        vk12.timelineSemaphore = true;
        vk12.uniformBufferStandardLayout = true;
        vk12.vulkanMemoryModel = true;
        vk12.vulkanMemoryModelDeviceScope = true;
        
        
        vk11.multiview = true;
        vk11.shaderDrawParameters = true;
        vk11.variablePointers = true;
        vk11.variablePointersStorageBuffer = true;
        vk11.storageBuffer16BitAccess = true;
        vk11.uniformAndStorageBuffer16BitAccess = true;
        vk11.storageInputOutput16 = GetVulkanPhysicalDeviceFeatures<vk::PhysicalDeviceVulkan11Features>().storageInputOutput16;

        features2.features.vertexPipelineStoresAndAtomics = true;
        features2.features.fragmentStoresAndAtomics = true;
        features2.features.multiDrawIndirect = true;
        features2.features.imageCubeArray = true;
        features2.features.depthClamp = true;
        features2.features.depthBiasClamp = true;
        features2.features.shaderCullDistance = true;
        features2.features.shaderClipDistance = true;
        features2.features.independentBlend = true;
        features2.features.inheritedQueries = true;
        features2.features.samplerAnisotropy = true;
        features2.features.sampleRateShading = true;
        features2.features.textureCompressionBC = true;
        features2.features.shaderInt16 = true;
        features2.features.geometryShader = true;
        features2.features.shaderSampledImageArrayDynamicIndexing = true;
        features2.features.shaderStorageImageArrayDynamicIndexing = true;
        features2.features.shaderUniformBufferArrayDynamicIndexing = true;
        features2.features.drawIndirectFirstInstance = true;
        features2.features.shaderStorageImageWriteWithoutFormat = true;
        features2.features.multiViewport = true;
        features2.features.pipelineStatisticsQuery = true;
        features2.features.fullDrawIndexUint32 = true;
        features2.features.shaderInt64 = true;

        const auto create_info 
            = vk::DeviceCreateInfo{}
                .setQueueCreateInfos(queues)
                .setPEnabledExtensionNames(extensions)
                .setPNext(p_next);
                ;

        const auto device_or_res = m_physical_device.createDevice(create_info);
        if (!device_or_res.has_value()) {
            Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID{0}, "Failed to create device");
            return Vk_To(device_or_res.result);
        }

        m_device = device_or_res.value;

        {
			m_queues[static_cast<u32>(QueueType::eGeneral)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eGeneral)], 0);

			// if compute queue has own family
			if (m_queue_families[static_cast<u32>(QueueType::eCompute)] != m_queue_families[static_cast<u32>(QueueType::eGeneral)]) {
				m_queues[static_cast<u32>(QueueType::eCompute)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eCompute)], 0);
                Message(MessageSeverity::eInfo, MessageCategory::eRHI, MessageID{0}, std::format("Compute queue uses own family, index: {} ", m_queue_families[static_cast<u32>(QueueType::eCompute)]));
			}
			else if (general_queue_create_info.queueCount > 1) {
				m_queues[static_cast<u32>(QueueType::eCompute)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eCompute)], 1);
                Message(MessageSeverity::eInfo, MessageCategory::eRHI, MessageID{0}, std::format("Compute queue uses graphics queue family, index: {} ", m_queue_families[static_cast<u32>(QueueType::eCompute)]));
			}
			else {
				m_queues[static_cast<u32>(QueueType::eCompute)] = m_queues[static_cast<u32>(QueueType::eGeneral)];
                Message(MessageSeverity::eInfo, MessageCategory::eRHI, MessageID{0}, std::format("Compute queue same with graphics queue, index: {} ", m_queue_families[static_cast<u32>(QueueType::eCompute)]));
			}

			if (m_queue_families[static_cast<u32>(QueueType::eCopy)] == m_queue_families[static_cast<u32>(QueueType::eGeneral)]) {
				if (general_queue_create_info.queueCount > 1) {
					m_queues[static_cast<u32>(QueueType::eCopy)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eGeneral)], 1);
                    Message(MessageSeverity::eInfo, MessageCategory::eRHI, MessageID{0}, std::format("Transfer queue uses graphics queue family, index: {} ", m_queue_families[static_cast<u32>(QueueType::eCopy)]));
				}
				else {
					m_queues[static_cast<u32>(QueueType::eCopy)] = m_queues[static_cast<u32>(QueueType::eGeneral)];
                    Message(MessageSeverity::eInfo, MessageCategory::eRHI, MessageID{0}, std::format("Transfer queue same with graphics queue, index: {} ", m_queue_families[static_cast<u32>(QueueType::eCopy)]));
				}
			}
			else if (m_queue_families[static_cast<u32>(QueueType::eCopy)] == m_queue_families[static_cast<u32>(QueueType::eCompute)]) {
				if (compute_queue_create_info.queueCount > 1) {
					m_queues[static_cast<u32>(QueueType::eCopy)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eCompute)], 1);
                    Message(MessageSeverity::eInfo, MessageCategory::eRHI, MessageID{0}, std::format("Transfer queue uses compute queue family, index: {} ", m_queue_families[static_cast<u32>(QueueType::eCopy)]));
				}
				else {
					m_queues[static_cast<u32>(QueueType::eCopy)] = m_queues[static_cast<u32>(QueueType::eCompute)];
                    Message(MessageSeverity::eInfo, MessageCategory::eRHI, MessageID{0}, std::format("Transfer queue same with compute queue, index: {} ", m_queue_families[static_cast<u32>(QueueType::eCopy)]));
				}
			}
			else /* transfer queue has own family */ {
				m_queues[static_cast<u32>(QueueType::eCopy)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eCopy)], 0);
                Message(MessageSeverity::eInfo, MessageCategory::eRHI, MessageID{0}, std::format("Transfer queue uses own family, index: {} ", m_queue_families[static_cast<u32>(QueueType::eCopy)]));
			}
		}

        SET_DEBUG_NAME_VK_OBJECT(GetDevice(), m_queues[static_cast<u32>(QueueType::eGeneral)], "general queue");
        SET_DEBUG_NAME_VK_OBJECT(GetDevice(), m_queues[static_cast<u32>(QueueType::eCompute)], "compute queue");
        SET_DEBUG_NAME_VK_OBJECT(GetDevice(), m_queues[static_cast<u32>(QueueType::eCopy)], "copy queue");

        VULKAN_HPP_DEFAULT_DISPATCHER.init(m_device);
        return Result::eSuccess;
    }

    Result Device::CreateVmaAllocator() noexcept {
        VmaVulkanFunctions vulkan_functions{};
        vulkan_functions.vkGetInstanceProcAddr = vk::detail::defaultDispatchLoaderDynamic.vkGetInstanceProcAddr;
        vulkan_functions.vkGetDeviceProcAddr = vk::detail::defaultDispatchLoaderDynamic.vkGetDeviceProcAddr;

        VmaAllocatorCreateInfo create_info{};
        create_info.pVulkanFunctions = &vulkan_functions;
        create_info.instance = m_instance;
        create_info.device = m_device;
        create_info.physicalDevice = m_physical_device;
        create_info.vulkanApiVersion = VK_API_VERSION_1_4;
        create_info.pAllocationCallbacks = TO_C_CONST_PTR(*m_vk_alloc_callbacks);
        create_info.pDeviceMemoryCallbacks = m_vma_device_alloc_callbacks;
        create_info.flags
            = VMA_ALLOCATOR_CREATE_EXTERNALLY_SYNCHRONIZED_BIT
            | VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT
            | VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT
            | VMA_ALLOCATOR_CREATE_KHR_MAINTENANCE4_BIT
            | VMA_ALLOCATOR_CREATE_KHR_MAINTENANCE5_BIT
            ;

        return Vk_To(vk::Result(vmaCreateAllocator(&create_info, &m_vma_allocator)));
    }

    Result Device::CreateDescriptorManager() noexcept {
        if (m_vk_device_features.descriptor_heap) {
            const auto manager_or_result = DescriptorManagerHeap::Create(*this);
            if (!manager_or_result.has_value()) {
                Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID{0}, "Failed to create descriptor manager");
                return manager_or_result.error();
            }
            m_descriptor_manager = manager_or_result.value();
        }
        else {
            const auto manager_or_result = DescriptorManagerBuffer::Create(*this);
            if (!manager_or_result.has_value()) {
                Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID{0}, "Failed to create descriptor manager");
                return manager_or_result.error();
            }
            m_descriptor_manager = manager_or_result.value();
        }
        return Result::eSuccess;
    }

    Result Device::CreateSlangSession() noexcept {
        slang::createGlobalSession(&m_compiler_global_session);
        if (!m_compiler_global_session) {
            Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID{0}, "Failed to create slang global session");
            return Result::eUnknown;
        }
        
        std::vector<slang::CompilerOptionEntry> options;

        options.emplace_back(slang::CompilerOptionEntry {
            slang::CompilerOptionName::Optimization,
            { slang::CompilerOptionValueKind::Int, 3 * !GetSettings().shader_debug }
        });
        options.emplace_back(slang::CompilerOptionEntry {
            slang::CompilerOptionName::VulkanUseEntryPointName,
            { slang::CompilerOptionValueKind::Int, 1 }
        });
        options.emplace_back(slang::CompilerOptionEntry {
            slang::CompilerOptionName::EmitSpirvDirectly,
            { slang::CompilerOptionValueKind::Int, 1 }
        });
        options.emplace_back(slang::CompilerOptionEntry {
            slang::CompilerOptionName::ForceCLayout,
            { slang::CompilerOptionValueKind::Int, 1 }
        });
        options.emplace_back(slang::CompilerOptionEntry {
            slang::CompilerOptionName::MatrixLayoutColumn,
            { slang::CompilerOptionValueKind::Int, 1 }
        });
        options.emplace_back(slang::CompilerOptionEntry {
            slang::CompilerOptionName::DebugInformation,
            { slang::CompilerOptionValueKind::Int, 
                static_cast<int32_t>(GetSettings().shader_debug ? SLANG_DEBUG_INFO_LEVEL_MAXIMAL : SLANG_DEBUG_INFO_LEVEL_NONE) }
        });
        options.emplace_back(slang::CompilerOptionEntry {
            slang::CompilerOptionName::Capability,
            { slang::CompilerOptionValueKind::Int, m_compiler_global_session->findCapability("vk_mem_model") }
        });
        options.emplace_back(slang::CompilerOptionEntry {
            slang::CompilerOptionName::Capability,
            { slang::CompilerOptionValueKind::Int, m_compiler_global_session->findCapability("spvVulkanMemoryModelKHR") }
        });
        options.emplace_back(slang::CompilerOptionEntry {
            slang::CompilerOptionName::Capability,
            { slang::CompilerOptionValueKind::Int, m_compiler_global_session->findCapability("spvVulkanMemoryModelDeviceScopeKHR") }
        });
        options.emplace_back(slang::CompilerOptionEntry {
            slang::CompilerOptionName::Capability,
            { slang::CompilerOptionValueKind::Int, m_compiler_global_session->findCapability("spvDemoteToHelperInvocation") }
        });
        if (GetSettings().shader_debug) {
            options.emplace_back(slang::CompilerOptionEntry {
                slang::CompilerOptionName::DebugInformation,
                { slang::CompilerOptionValueKind::Int, SLANG_DEBUG_INFO_LEVEL_MAXIMAL }
            });
            options.emplace_back(slang::CompilerOptionEntry {
                slang::CompilerOptionName::LineDirectiveMode,
                { slang::CompilerOptionValueKind::Int, SLANG_LINE_DIRECTIVE_MODE_NONE }
            });
        }
        if (m_vk_device_features.descriptor_heap) {
            vk::PhysicalDeviceDescriptorHeapPropertiesEXT dst_heap_properties{};
            {
                vk::PhysicalDeviceProperties2 properties2{};
                properties2.pNext = &dst_heap_properties;
                GetPhysicalDevice().getProperties2(&properties2);
            }

            options.emplace_back(slang::CompilerOptionEntry {
                slang::CompilerOptionName::Capability,
                { slang::CompilerOptionValueKind::Int, m_compiler_global_session->findCapability("spvDescriptorHeapEXT") }
            });

            options.emplace_back(slang::CompilerOptionEntry {
                slang::CompilerOptionName::SPIRVResourceHeapStride,
                { slang::CompilerOptionValueKind::Int, static_cast<int32_t>(
                    std::max(dst_heap_properties.imageDescriptorSize, dst_heap_properties.bufferDescriptorSize)) }
            });

            options.emplace_back(slang::CompilerOptionEntry {
                slang::CompilerOptionName::SPIRVSamplerHeapStride,
                { slang::CompilerOptionValueKind::Int, static_cast<int32_t>(dst_heap_properties.samplerDescriptorSize) }
            });
        }
        if (m_device_info.features.shader_stencil_export) {
            options.emplace_back(slang::CompilerOptionEntry {
                slang::CompilerOptionName::Capability,
                { slang::CompilerOptionValueKind::Int, m_compiler_global_session->findCapability("spvStencilExportEXT") }
            });
        }

        slang::TargetDesc target_desc{};
        target_desc.compilerOptionEntries = options.data();
        target_desc.compilerOptionEntryCount = options.size();
        target_desc.format = SLANG_SPIRV;
        target_desc.profile = m_compiler_global_session->findProfile("sm_6_7");

        std::vector<slang::PreprocessorMacroDesc> macros;
        if (m_vk_device_features.input_output_16)
            macros.push_back(slang::PreprocessorMacroDesc{"DnmRHI_Input_Output16", "1"});

        if (m_vk_device_features.descriptor_heap)
            macros.push_back(slang::PreprocessorMacroDesc{"DnmRHI_Use_Descriptor_Heap", "1"});

        slang::SessionDesc session_desc{};
        session_desc.preprocessorMacros = macros.data();
        session_desc.preprocessorMacroCount = macros.size();
        session_desc.targetCount = 1;
        session_desc.targets = &target_desc;

        m_compiler_global_session->createSession(session_desc, &m_compiler_session);
        if (!m_compiler_session) {
            Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID{0}, "Failed to create slang compiler session");
            return Result::eUnknown;
        }
        return Result::eSuccess;
    }

    ResultOr<DnmRHI::Buffer *> Device::ICreateBuffer(const BufferDesc &desc) noexcept {
        vk::BufferUsageFlags usage_flags{};

        if (desc.flags.Has(BufferFlagBit::eConditional))
            usage_flags |= vk::BufferUsageFlagBits::eConditionalRenderingEXT;
        if (desc.flags.Has(BufferFlagBit::eIndex))
            usage_flags |= vk::BufferUsageFlagBits::eIndexBuffer;
        if (desc.flags.Has(BufferFlagBit::eIndirect))
            usage_flags |= vk::BufferUsageFlagBits::eIndirectBuffer;
        if (desc.flags.Has(BufferFlagBit::eStorage))
            usage_flags |= {vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eShaderDeviceAddress};
        if (desc.flags.Has(BufferFlagBit::eUniform))
            usage_flags |= vk::BufferUsageFlagBits::eUniformBuffer | vk::BufferUsageFlagBits::eShaderDeviceAddress;
        if (desc.flags.Has(BufferFlagBit::eCopySrc))
            usage_flags |= vk::BufferUsageFlagBits::eTransferSrc;
        if (desc.flags.Has(BufferFlagBit::eCopyDst))
            usage_flags |= vk::BufferUsageFlagBits::eTransferDst;

        u32 family_indices[3]{};
        u32 family_count{1};
        family_indices[0] = m_queue_families[static_cast<u32>(QueueType::eGeneral)];
        family_indices[1] = m_queue_families[static_cast<u32>(QueueType::eCompute)];
        family_indices[2] = m_queue_families[static_cast<u32>(QueueType::eCopy)];

        const b8 compute_queue_has_own_family = m_queue_families[static_cast<u32>(QueueType::eCompute)] != m_queue_families[static_cast<u32>(QueueType::eGeneral)];
        const b8 copy_queue_has_own_family = m_queue_families[static_cast<u32>(QueueType::eCopy)] != m_queue_families[static_cast<u32>(QueueType::eGeneral)]
            && m_queue_families[static_cast<u32>(QueueType::eCopy)] != m_queue_families[static_cast<u32>(QueueType::eCompute)];
            
        if (compute_queue_has_own_family)
            ++family_count;

        if (copy_queue_has_own_family)
            ++family_count;

        // i dont seen yet any case when compute queue has own family but copy queue not, so this is just for safety
        if (!compute_queue_has_own_family && copy_queue_has_own_family)
            family_indices[1] = family_indices[2];

        const auto create_info
            = vk::BufferCreateInfo{}
                .setSize(desc.size)
                .setUsage(usage_flags)
                .setSharingMode(vk::SharingMode::eConcurrent)
                .setPQueueFamilyIndices(family_indices)
                .setQueueFamilyIndexCount(family_count)
                ;

        VmaAllocationCreateInfo alloc_create_info{};
        if (desc.host_memory_usage != HostMemoryAccess::eNone) {
            alloc_create_info.requiredFlags = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
            alloc_create_info.flags |= VMA_ALLOCATION_CREATE_MAPPED_BIT;
            alloc_create_info.flags |= (desc.host_memory_usage == HostMemoryAccess::eWrite) ? VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT : VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT;
        }

        if (desc.memory_type == MemoryType::eDevice)
            alloc_create_info.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
        else if (desc.memory_type == MemoryType::eHost)
            alloc_create_info.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
        else
            alloc_create_info.usage = VMA_MEMORY_USAGE_AUTO;

        vk::Buffer buffer{};
        VmaAllocation alloc{};
        VmaAllocationInfo alloc_info{};
        VkResult res{};
        // TODO: handle result
        if (desc.align == 0)
            res = vmaCreateBuffer(GetAllocator(), (VkBufferCreateInfo *)&create_info, &alloc_create_info, (VkBuffer *)&buffer, &alloc, &alloc_info);
        else
            res = vmaCreateBufferWithAlignment(GetAllocator(), (VkBufferCreateInfo *)&create_info, &alloc_create_info, desc.align, (VkBuffer *)&buffer, &alloc, &alloc_info);

        if (res != VK_SUCCESS) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create buffer, vk::Result: {}", vk::to_string(vk::Result(res))));
            return std::unexpected{Vk_To(vk::Result(res))};
        }

        u8 *const mapped_ptr = (desc.host_memory_usage != HostMemoryAccess::eNone) ? static_cast<u8 *>(alloc_info.pMappedData) : nullptr;
        const u64 device_address = (create_info.usage & vk::BufferUsageFlagBits::eShaderDeviceAddress) ? GetDevice().getBufferAddress(buffer) : u64{};

        if (!desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetDevice(), buffer, desc.name.data());

        return new Buffer(*this, desc, buffer, alloc, mapped_ptr, device_address);
    }
    ResultOr<DnmRHI::Image *> Device::ICreateImage(const ImageDesc &desc) noexcept {
        VmaAllocationCreateInfo alloc_create_info{};
        alloc_create_info.usage = VMA_MEMORY_USAGE_AUTO;

        vk::ImageCreateFlags flags{};
        if ((desc.type == DnmRHI::ImageType::e2D) && (desc.extent.depth % 6) == 0) flags |= vk::ImageCreateFlagBits::eCubeCompatible;
        if (desc.type == DnmRHI::ImageType::e3D) flags |= vk::ImageCreateFlagBits::e2DArrayCompatible;

        u32 family_indices[3]{};
        u32 family_count{1};
        family_indices[0] = m_queue_families[static_cast<u32>(QueueType::eGeneral)];
        family_indices[1] = m_queue_families[static_cast<u32>(QueueType::eCompute)];
        family_indices[2] = m_queue_families[static_cast<u32>(QueueType::eCopy)];

        const b8 compute_queue_has_own_family = m_queue_families[static_cast<u32>(QueueType::eCompute)] != m_queue_families[static_cast<u32>(QueueType::eGeneral)];
        const b8 copy_queue_has_own_family = m_queue_families[static_cast<u32>(QueueType::eCopy)] != m_queue_families[static_cast<u32>(QueueType::eGeneral)]
            && m_queue_families[static_cast<u32>(QueueType::eCopy)] != m_queue_families[static_cast<u32>(QueueType::eCompute)];
            
        if (compute_queue_has_own_family)
            ++family_count;

        if (copy_queue_has_own_family)
            ++family_count;

        // i dont seen yet any case when compute queue has own family but copy queue not, so this is just for safety
        if (!compute_queue_has_own_family && copy_queue_has_own_family)
            family_indices[1] = family_indices[2];

        const auto image_create_info
            = vk::ImageCreateInfo{}
                .setImageType(To_Vk(desc.type))
                .setFormat(To_Vk(desc.format))
                .setInitialLayout(vk::ImageLayout::eUndefined)
                .setExtent({desc.extent.width, desc.extent.height, desc.type == DnmRHI::ImageType::e3D ? desc.extent.depth : 1u})
                .setMipLevels(desc.mipmap_count)
                .setArrayLayers(desc.type != DnmRHI::ImageType::e3D ? desc.extent.depth : 1)
                .setSamples(static_cast<vk::SampleCountFlagBits>(desc.sample_count))
                .setTiling(vk::ImageTiling::eOptimal)
                .setUsage(To_Vk(desc.flags, IsColorFormat(desc.format)))
                .setSharingMode((family_count > 1) ? vk::SharingMode::eConcurrent : vk::SharingMode::eExclusive)
                .setPQueueFamilyIndices(family_indices)
                .setQueueFamilyIndexCount(family_count)
                ;

        vk::Image image{};
        VmaAllocation allocation{};
        const auto res = vmaCreateImage(GetAllocator(), TO_C_CONST_PTR(image_create_info), &alloc_create_info, TO_C_PTR(image), &allocation, nullptr);

        if (res != VK_SUCCESS) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create image, vk::Result: {}", vk::to_string(vk::Result(res))));
            return std::unexpected{Vk_To(vk::Result(res))};
        }

        if (!desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetDevice(), image, desc.name.data());

        return new Image(*this, desc, image, allocation);
    }
    ResultOr<DnmRHI::CommandBuffer *> Device::ICreateCommandBuffer(const CommandBufferDesc &desc) noexcept {
        const auto cmd_pool_or_result = GetDevice().createCommandPool(
            vk::CommandPoolCreateInfo(
                vk::CommandPoolCreateFlagBits{}, 
                GetQueueFamilyIndex(desc.queue_type)), GetAllocationCallbacks());

        if (!cmd_pool_or_result.has_value()) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create command pool, vk::Result: {}", vk::to_string(cmd_pool_or_result.result)));
            return std::unexpected{Vk_To(cmd_pool_or_result.result)};
        }

        const auto command_pool = cmd_pool_or_result.value;

        const auto cmd_buffers_or_result = GetDevice().allocateCommandBuffers(
            vk::CommandBufferAllocateInfo(
                command_pool, 
                To_Vk(desc.type), 
                1));

        if (!cmd_buffers_or_result.has_value()) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create command buffer, vk::Result: {}", vk::to_string(cmd_buffers_or_result.result)));
            return std::unexpected{Vk_To(cmd_buffers_or_result.result)};
        }

        const auto command_buffer = cmd_buffers_or_result.value[0];

        if (!desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetDevice(), command_pool, std::format("{} (command pool)", desc.name).c_str());
        if (!desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetDevice(), command_buffer, std::format("{} (command buffer)", desc.name).c_str());

        return new CommandBuffer(*this, desc, command_pool, command_buffer);
    }
    ResultOr<DnmRHI::GraphicsPipeline *> Device::ICreateGraphicsPipeline(const GraphicsPipelineDesc &desc) noexcept {
        std::vector<vk::ShaderModuleCreateInfo> shader_modules;
        std::vector<vk::PipelineShaderStageCreateInfo> shader_stages;
        shader_stages.reserve(desc.shaders.size());
        shader_modules.reserve(desc.shaders.size());

        for (const auto &shader : desc.shaders) {
            const auto *shader_header = DnmRHI::GetShaderCodeHeader(*shader);
            const auto shader_byte_code = shader_header->GetShaderCode();

            const auto &shader_module = shader_modules.emplace_back(
                vk::ShaderModuleCreateFlags{},
                shader_byte_code.size(),
                reinterpret_cast<const u32 *>(shader_byte_code.data())
            );

            shader_stages.emplace_back(
                vk::PipelineShaderStageCreateFlags{},
                To_Vk(shader_header->stage), 
                VK_NULL_HANDLE,
                shader_header->GetShaderEntryPointName().data(), 
                nullptr, 
                &shader_module);
        }

        std::vector<vk::PipelineColorBlendAttachmentState> attachments;
        for (const auto &attachment : desc.color_output_state.color_attachment_formats)
            attachments.push_back(
                vk::PipelineColorBlendAttachmentState{}
                    .setBlendEnable(attachment.blend_enable)
                    .setDstColorBlendFactor(To_Vk(attachment.dst_color_blend_factor))
                    .setSrcColorBlendFactor(To_Vk(attachment.src_color_blend_factor))
                    .setDstAlphaBlendFactor(To_Vk(attachment.dst_alpha_blend_factor))
                    .setSrcAlphaBlendFactor(To_Vk(attachment.src_alpha_blend_factor))
                    .setColorBlendOp(To_Vk(attachment.color_blend_op))
                    .setAlphaBlendOp(To_Vk(attachment.alpha_blend_op))
                    .setColorWriteMask(To_Vk(attachment.color_write_mask))
            );

        const auto color_blend_state_create_info
            = vk::PipelineColorBlendStateCreateInfo{}
                .setAttachments(attachments)
                ;

        const auto depth_stencil_state_create_info
            = vk::PipelineDepthStencilStateCreateInfo{}
                .setDepthTestEnable(desc.depth_stencil_state.depth_test_enable)
                .setDepthWriteEnable(desc.depth_stencil_state.depth_write_enable)
                .setDepthCompareOp(To_Vk(desc.depth_stencil_state.depth_test_compare_op))
                .setStencilTestEnable(desc.depth_stencil_state.stencil_test_enable)
                .setFront(vk::StencilOpState{}
                    .setFailOp(To_Vk(desc.depth_stencil_state.stencil_front_op.fail_op))
                    .setPassOp(To_Vk(desc.depth_stencil_state.stencil_front_op.pass_op))
                    .setCompareOp(To_Vk(desc.depth_stencil_state.stencil_front_op.compare_op))
                    .setDepthFailOp(To_Vk(desc.depth_stencil_state.stencil_front_op.depth_fail_op))
                    .setCompareMask(desc.depth_stencil_state.stencil_front_op.compare_mask)
                    .setWriteMask(desc.depth_stencil_state.stencil_front_op.write_mask)
                )
                .setBack(vk::StencilOpState{}
                    .setFailOp(To_Vk(desc.depth_stencil_state.stencil_back_op.fail_op))
                    .setPassOp(To_Vk(desc.depth_stencil_state.stencil_back_op.pass_op))
                    .setCompareOp(To_Vk(desc.depth_stencil_state.stencil_back_op.compare_op))
                    .setDepthFailOp(To_Vk(desc.depth_stencil_state.stencil_back_op.depth_fail_op))
                    .setCompareMask(desc.depth_stencil_state.stencil_back_op.compare_mask)
                    .setWriteMask(desc.depth_stencil_state.stencil_back_op.write_mask)
                );

        std::vector<vk::DynamicState> dynamic_states {
            vk::DynamicState::eViewport,
            vk::DynamicState::eScissor
        };

        if (desc.depth_stencil_state.stencil_test_enable) 
            dynamic_states.push_back(vk::DynamicState::eStencilReference);

        const auto dynamic_state_create_info
            = vk::PipelineDynamicStateCreateInfo{}
                .setDynamicStates(dynamic_states);

        const auto input_assembly_state_create_info
            = vk::PipelineInputAssemblyStateCreateInfo{}
                .setTopology(To_Vk(desc.rasterization_state.primitive_topology))
                ;

        const auto vertex_input_state_create_info
            = vk::PipelineVertexInputStateCreateInfo{}
                ;

        const auto rasterization_state_create_info
            = vk::PipelineRasterizationStateCreateInfo{}
                .setCullMode(To_Vk(desc.rasterization_state.cull_mode))
                .setPolygonMode(To_Vk(desc.rasterization_state.polygon_mode))
                .setLineWidth(1.f)
                .setFrontFace(To_Vk(desc.rasterization_state.front_face))
                ;
                
        const auto viewport_state_create_info
            = vk::PipelineViewportStateCreateInfo{}
                .setViewportCount(desc.rasterization_state.viewport_count)
                .setScissorCount(desc.rasterization_state.scissor_count)
                ;

        const auto multisample_state_create_info
            = vk::PipelineMultisampleStateCreateInfo{}
                .setRasterizationSamples(static_cast<vk::SampleCountFlagBits>(desc.rasterization_state.sample_count))
                .setSampleShadingEnable(desc.rasterization_state.sample_shading_enable)
                ;

        const auto create_flags_2
            = vk::PipelineCreateFlags2CreateInfo{}
                .setFlags(GetVulkanDeviceFeatures().descriptor_heap ? 
                    vk::PipelineCreateFlagBits2::eDescriptorHeapEXT
                    : vk::PipelineCreateFlagBits2::eDescriptorBufferEXT)
                ;

        std::vector<vk::Format> attachments_formats;
        for (const auto &attachment : desc.color_output_state.color_attachment_formats)
            attachments_formats.push_back(To_Vk(attachment.format));

        const auto rendering_info
            = vk::PipelineRenderingCreateInfo{}
                .setColorAttachmentFormats(attachments_formats)
                .setDepthAttachmentFormat(To_Vk(desc.depth_stencil_state.attachment_format))
                .setStencilAttachmentFormat(IsDepthStencilFormat(desc.depth_stencil_state.attachment_format) ? To_Vk(desc.depth_stencil_state.attachment_format) : vk::Format::eUndefined)
                .setPNext(&create_flags_2)
                ;

        const auto pipeline_or_result = GetDevice().createGraphicsPipeline(
                {},
                vk::GraphicsPipelineCreateInfo{}
                    .setLayout(GetDescriptorManager()->GetPipelineLayout())
                    .setStages(shader_stages)
                    .setPColorBlendState(&color_blend_state_create_info)
                    .setPDepthStencilState(&depth_stencil_state_create_info)
                    .setPDynamicState(&dynamic_state_create_info)
                    .setPInputAssemblyState(&input_assembly_state_create_info)
                    .setPVertexInputState(&vertex_input_state_create_info)
                    .setPRasterizationState(&rasterization_state_create_info)
                    .setPViewportState(&viewport_state_create_info)
                    .setPMultisampleState(&multisample_state_create_info)
                    .setPNext(&rendering_info),
                GetAllocationCallbacks()
            );
        
        if (!pipeline_or_result.has_value()) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create graphics pipeline, vk::Result: {}", vk::to_string(pipeline_or_result.result)));
            return std::unexpected{Vk_To(pipeline_or_result.result)};
        }

        if (!desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetDevice(), pipeline_or_result.value, desc.name.data());

        return new GraphicsPipeline(*this, desc, pipeline_or_result.value);
    }
    ResultOr<DnmRHI::ComputePipeline *> Device::ICreateComputePipeline(const ComputePipelineDesc &desc) noexcept {
        const auto *shader_header = DnmRHI::GetShaderCodeHeader(*desc.shader);
        const auto shader_byte_code = shader_header->GetShaderCode();

        const auto shader_module
            = vk::ShaderModuleCreateInfo{}
                .setPCode(reinterpret_cast<const u32 *>(shader_byte_code.data()))
                .setCodeSize(shader_byte_code.size())
                ;

        const auto shader_stage_create_info 
            = vk::PipelineShaderStageCreateInfo{}
                .setStage(vk::ShaderStageFlagBits::eCompute)
                .setPName(shader_header->GetShaderEntryPointName().data())
                .setPNext(&shader_module)
                ;

        const auto create_flags_2
            = vk::PipelineCreateFlags2CreateInfo{}
                .setFlags(GetVulkanDeviceFeatures().descriptor_heap ? 
                    vk::PipelineCreateFlagBits2::eDescriptorHeapEXT
                    : vk::PipelineCreateFlagBits2::eDescriptorBufferEXT)
                ;

        const auto pipeline_or_result = GetDevice().createComputePipeline(
            {},
            vk::ComputePipelineCreateInfo{}
                .setLayout(GetDescriptorManager()->GetPipelineLayout())
                .setStage(shader_stage_create_info)
                .setPNext(&create_flags_2),
            GetAllocationCallbacks()
        );

        if (!pipeline_or_result.has_value()) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create compute pipeline, vk::Result: {}", vk::to_string(pipeline_or_result.result)));
            return std::unexpected{Vk_To(pipeline_or_result.result)};
        }

        if (!desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetDevice(), pipeline_or_result.value, desc.name.data());

        return new ComputePipeline(*this, desc, pipeline_or_result.value);
    }
    ResultOr<DnmRHI::Semaphore *> Device::ICreateSemaphore(const SemaphoreDesc &desc) noexcept {
        const auto type_info 
            = vk::SemaphoreTypeCreateInfo{}
                .setInitialValue(desc.initial_value)
                .setSemaphoreType(vk::SemaphoreType::eTimeline)
                ;

        const auto create_info
            = vk::SemaphoreCreateInfo{}
                .setPNext(&type_info)
                ;

        const auto semaphore_or_value = GetDevice().createSemaphore(create_info, GetAllocationCallbacks());
        if (!semaphore_or_value.has_value()) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create semaphore, vk::Result: {}", vk::to_string(semaphore_or_value.result)));
            return std::unexpected{Vk_To(semaphore_or_value.result)};
        }

        if (!desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetDevice(), semaphore_or_value.value, desc.name.data());

        return new Semaphore(*this, desc, semaphore_or_value.value);
    }
    ResultOr<DnmRHI::Swapchain *> Device::ICreateSwapchain(const SwapchainDesc &desc) noexcept {
        vk::ResultValue<vk::SurfaceKHR> surface_or_result(vk::Result::eSuccess, vk::SurfaceKHR{});
        // TODO: headless for windows
        if (desc.window.platform == WindowPlatform::eHeadless) {
            surface_or_result = GetInstance().createHeadlessSurfaceEXT(
                vk::HeadlessSurfaceCreateInfoEXT{},
                GetAllocationCallbacks()
            );
        }

#ifdef DnmRHI_Platform_Win32
        else if (desc.window.platform == WindowPlatform::eWin32) {
            surface_or_result = GetInstance().createWin32SurfaceKHR(
                vk::Win32SurfaceCreateInfoKHR{}
                    .setHwnd(reinterpret_cast<HWND>(desc.window.win32_handle.hwnd))
                    .setHinstance(reinterpret_cast<HINSTANCE>(desc.window.win32_handle.hinstance)),
                GetAllocationCallbacks()
            );
        }
#else
        else if (desc.window.platform == WindowPlatform::eXcb) {
            surface_or_result = GetInstance().createXcbSurfaceKHR(
                vk::XcbSurfaceCreateInfoKHR{}
                    .setWindow(static_cast<u32>(desc.window.xcb_handle.window))
                    .setConnection(reinterpret_cast<xcb_connection_t *>(desc.window.xcb_handle.connection)),
                GetAllocationCallbacks()
            );
        }
        else if (desc.window.platform == WindowPlatform::eWayland) {
            surface_or_result = GetInstance().createWaylandSurfaceKHR(
                vk::WaylandSurfaceCreateInfoKHR{}
                    .setSurface(reinterpret_cast<wl_surface *>(desc.window.wayland_handle.surface))
                    .setDisplay(reinterpret_cast<wl_display *>(desc.window.wayland_handle.display)),
                GetAllocationCallbacks()
            );
        }
        else if (desc.window.platform == WindowPlatform::eXlib) {
            surface_or_result = GetInstance().createXlibSurfaceKHR(
                vk::XlibSurfaceCreateInfoKHR{}
                    .setWindow(static_cast<Window>(desc.window.xlib_handle.window))
                    .setDisplay(reinterpret_cast<Display *>(desc.window.xlib_handle.display)),
                GetAllocationCallbacks()
            );
        }
#endif
        if (!surface_or_result.has_value()) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create surface, vk::Result: {}", vk::to_string(surface_or_result.result)));
            return std::unexpected{Vk_To(surface_or_result.result)};
        }

        return new Swapchain(*this, desc, surface_or_result.value);
    }

    ResultOr<DnmRHI::ImageView *> Device::ICreateImageView(const ImageViewDesc &desc) noexcept {
        const auto image_view_create_info = vk::ImageViewCreateInfo{}
                    .setImage(static_cast<const Vk::Image *>(desc.image)->GetImage())
                    .setViewType(To_Vk(desc.type))
                    .setFormat(To_Vk(desc.image->GetDesc().format))
                    .setSubresourceRange(
                        vk::ImageSubresourceRange{}
                            .setAspectMask(To_Vk(desc.subresource.aspect_flags))
                            .setBaseMipLevel(desc.subresource.base_mipmap)
                            .setLevelCount(desc.subresource.mipmap_count)
                            .setBaseArrayLayer(desc.subresource.base_layer)
                            .setLayerCount(desc.subresource.layer_count)
                    );

        vk::ImageView image_view{};
        if (!GetVulkanDeviceFeatures().descriptor_heap 
            || desc.image->GetDesc().flags.Has(DnmRHI::ImageFlagBit::eAttachment) 
            || desc.image->GetDesc().flags.Has(DnmRHI::ImageFlagBit::eVariableRateShadingAttachment)) {
            const auto image_view_or_result = GetDevice().createImageView(image_view_create_info, GetAllocationCallbacks());

            if (!image_view_or_result.has_value()) {
                Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                    std::format("Failed to create image view, vk::Result: {}", vk::to_string(image_view_or_result.result)));
                return std::unexpected{Vk_To(image_view_or_result.result)};
            }
            image_view = image_view_or_result.value;
        }

        return new Vk::ImageView(*this, desc, image_view_create_info, image_view);
    }

    Result Device::IWriteUniformBufferDescriptor(u32 index, const DnmRHI::Buffer &buffer, BufferSubresource subresource) noexcept {
        const auto result = m_descriptor_manager->WriteUniformBufferDescriptor(index, static_cast<const Vk::Buffer &>(buffer), subresource);
        if (result != vk::Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to write uniform buffer descriptor, vk::Result: {}", vk::to_string(result)));
        }
        return Vk_To(result);
    }

    Result Device::IWriteSampledImageDescriptor(u32 index, const DnmRHI::ImageView &image_view) noexcept {
        const auto result = m_descriptor_manager->WriteSampledImageDescriptor(index, static_cast<const Vk::ImageView &>(image_view));
        if (result != vk::Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to write sampled image descriptor, vk::Result: {}", vk::to_string(result)));
        }
        return Vk_To(result);    
    }

    Result Device::IWriteStorageImageDescriptor(u32 index, const DnmRHI::ImageView &image_view) noexcept {
        const auto result = m_descriptor_manager->WriteStorageImageDescriptor(index, static_cast<const Vk::ImageView &>(image_view));
        if (result != vk::Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to write storage image descriptor, vk::Result: {}", vk::to_string(result)));
        }
        return Vk_To(result);
    }

    Result Device::IWriteSamplerDescriptor(u32 index, const SamplerDesc &sampler) noexcept {
        const auto result = m_descriptor_manager->WriteSamplerDescriptor(index, sampler);
        if (result != vk::Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to write sampler descriptor, vk::Result: {}", vk::to_string(result)));
        }
        return Vk_To(result);
    }

    Result Device::ISubmitCommandBuffer(const CommandBufferSubmitDesc &desc) noexcept {
        std::vector<vk::CommandBufferSubmitInfo> vk_command_buffers;
        std::vector<vk::SemaphoreSubmitInfo> vk_wait_semaphores;
        std::vector<vk::SemaphoreSubmitInfo> vk_signal_semaphores;
        vk_command_buffers.reserve(desc.command_buffers.size());
        vk_wait_semaphores.reserve(desc.wait_semaphores.size());
        vk_signal_semaphores.reserve(desc.signal_semaphores.size() + 1);

        const auto queue_type = desc.command_buffers[0]->GetDesc().queue_type;

        for (const auto &desc : desc.signal_semaphores)
            vk_signal_semaphores.emplace_back(
                static_cast<const Vk::Semaphore *>(desc.semaphore)->GetSemaphore(),
                desc.value,
                vk::PipelineStageFlagBits2::eAllCommands
            );

        for (const auto &desc : desc.wait_semaphores)
            vk_wait_semaphores.emplace_back(
                static_cast<const Vk::Semaphore *>(desc.semaphore)->GetSemaphore(),
                desc.value,
                vk::PipelineStageFlagBits2::eAllCommands
            );

        for (const auto *command_buffer : desc.command_buffers) {
            const auto *vk_command_buffer = static_cast<const Vk::CommandBuffer *>(command_buffer);
            vk_command_buffers.emplace_back(vk_command_buffer->GetCommandBuffer());

            vk_signal_semaphores.reserve(vk_command_buffer->GetUsedSwapchainImages().size());
            vk_wait_semaphores.reserve(vk_command_buffer->GetUsedSwapchainImages().size());
            for (const auto &swapchain_image_info : vk_command_buffer->GetUsedSwapchainImages()) {
                auto &swapchain = *static_cast<Vk::Swapchain *>(swapchain_image_info.swapchain);
                const auto vk_image_index = swapchain.GetVkImageIndex();

                const auto swapchain_available_semaphore = swapchain.GetImageAvailableSemaphore()[swapchain_image_info.image_index];
                const auto image_acquired_semaphore = swapchain.GetImageAcquireSemaphores()[swapchain.GetFrameIndex()];

                vk_signal_semaphores.emplace_back(swapchain_available_semaphore, 0, vk::PipelineStageFlagBits2::eAllCommands);
                vk_wait_semaphores.emplace_back(image_acquired_semaphore, 0, vk::PipelineStageFlagBits2::eAllCommands);
            }
        }

        const auto submit_info
            = vk::SubmitInfo2{}
                .setCommandBufferInfos(vk_command_buffers)
                .setWaitSemaphoreInfos(vk_wait_semaphores)
                .setSignalSemaphoreInfos(vk_signal_semaphores);

        vk::Result result;

        switch (queue_type) {
            case QueueType::eGeneral:
                result = m_queues[static_cast<u32>(QueueType::eGeneral)].submit2(submit_info); break;
            case QueueType::eCompute:
                result = m_queues[static_cast<u32>(QueueType::eCompute)].submit2(submit_info); break;
            case QueueType::eCopy:
                result = m_queues[static_cast<u32>(QueueType::eCopy)].submit2(submit_info); break;
            default: std::unreachable();
        }

        // TODO: handle result
        if (result != vk::Result::eSuccess) return Result::eUnknown;

        return Result::eSuccess;
    }

    Result Device::IWaitSemaphore(const WaitSemaphoreDesc &desc) noexcept {
        std::vector<vk::Semaphore> semaphores{};
        std::vector<u64> values{};
        semaphores.reserve(desc.semaphores.size());
        values.reserve(desc.semaphores.size());

        for (const auto &semaphore : desc.semaphores) {
            semaphores.emplace_back(static_cast<const Semaphore *>(semaphore.semaphore)->GetSemaphore());
            values.emplace_back(semaphore.value);
        }

        const auto result = m_device.waitSemaphores(
            vk::SemaphoreWaitInfo{}
                .setSemaphores(semaphores)
                .setValues(values)
                .setFlags(desc.any ? vk::SemaphoreWaitFlagBits::eAny : vk::SemaphoreWaitFlagBits{}),
            desc.timeout);

        return Vk_To(result);
    }

    Result Device::IPresent(const PresentDesc &desc) noexcept {
        const auto &swapchain = static_cast<const Vk::Swapchain &>(*desc.swapchain);
        const auto vk_image_index = swapchain.GetVkImageIndex();
        const auto vk_swapchain = swapchain.GetSwapchain();

        const auto cmd_finished_semaphore = swapchain.GetImageAvailableSemaphore()[vk_image_index];

        const auto present_info
            = vk::PresentInfoKHR{}
                .setSwapchains(vk_swapchain)
                .setImageIndices(vk_image_index)
                .setWaitSemaphores(cmd_finished_semaphore)
                ;

        const auto result = m_queues[static_cast<u32>(QueueType::eGeneral)].presentKHR(present_info);

        return Vk_To(result);
    }
}
