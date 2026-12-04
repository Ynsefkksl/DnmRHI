#include <DnmRHI/Platform/Vulkan/Device.hpp>
#include <DnmRHI/Platform/Vulkan/ComputePipeline.hpp>
#include <DnmRHI/Platform/Vulkan/GraphicsPipeline.hpp>
#include <DnmRHI/Platform/Vulkan/DescriptorManager.hpp>
#include <DnmRHI/Platform/Vulkan/Semaphore.hpp>
#include <DnmRHI/Platform/Vulkan/CommandBuffer.hpp>
#include <DnmRHI/Platform/Vulkan/Swapchain.hpp>
#include <DnmRHI/Platform/Vulkan/ImageView.hpp>
#include <DnmRHI/Shader/ByteCodeHeader.hpp>
#include <vulkan/vulkan_profiles.h>

#include <slang/slang.h>
#include <slang/slang-com-ptr.h>
#include <slang/slang-com-helper.h>

#include <set>
#include <vector>

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

#define ADD_P_NEXT(struct_name) do {struct_name.pNext = p_next; \
			                    p_next = &struct_name;} while(0)

#define FEATURE_MUST_BE_SUPPORTED(feature) if (b8(feature) != true) { is_suitable = false; }
#define PROPERTY_MUST_BE_GTE(property, value) if (property < value) { is_suitable = false; }
#define PROPERTY_MUST_BE_SUPPORTED(property) if (b8(property) != true) { is_suitable = false; }

// TODO:
namespace DnmRHI {
    #define MAKE_BLOCK_CAPABILITIES(name) VpBlockProperties{c_Vp_Profile, c_Vp_Profile.specVersion, name}

    static constexpr auto c_Vp_Profile =
        VpProfileProperties{"VP_DNMRHI_VulkanRequirements", VK_API_VERSION_1_4};

    static constexpr VpBlockProperties c_Vp_Profile_Capabilities[] = {
        MAKE_BLOCK_CAPABILITIES("Baseline"),
        MAKE_BLOCK_CAPABILITIES("DescriptorHeap"),
        MAKE_BLOCK_CAPABILITIES("PageableDeviceLocalMemory"),
        MAKE_BLOCK_CAPABILITIES("UnifiedImageLayouts"),
        MAKE_BLOCK_CAPABILITIES("ShaderStencilExport"),
        MAKE_BLOCK_CAPABILITIES("MeshAndTaskShaderDerivatives"),
        MAKE_BLOCK_CAPABILITIES("Maintenance9"),
        MAKE_BLOCK_CAPABILITIES("InputOutput16"),
        MAKE_BLOCK_CAPABILITIES("SwapchainMaintenance1"),
        MAKE_BLOCK_CAPABILITIES("RayTracingInvocationReorder"),
        MAKE_BLOCK_CAPABILITIES("OpacityMicromap"),
        MAKE_BLOCK_CAPABILITIES("DebugUtils"),
    };

    static const char* c_Required_Blocks[] = {
        "Baseline"
    };

    static const char* c_Optional_Blocks[] = { "DescriptorHeap", "PageableDeviceLocalMemory", "UnifiedImageLayouts",
        "ShaderStecilExport", "MeshAndTaskShaderDerivatives", "Maintenance9",
        "SwapchainMaintenance1", "DebugUtils""RayTracingInvocationReorder", "OpacityMicromap" };

    #undef MAKE_BLOCK_CAPABILITIES

    static std::vector<std::string> BlockDeviceExts(VpFunctions vp_funcs, const VpProfileProperties& p, const char* block) {
        uint32_t n = 0;
        vpGetProfileDeviceExtensionProperties(vp_funcs, &p, block, &n, nullptr);
        std::vector<VkExtensionProperties> v(n);
        vpGetProfileDeviceExtensionProperties(vp_funcs, &p, block, &n, v.data());
        std::vector<std::string> out;
        for (auto& e : v) out.emplace_back(e.extensionName);
        return out;
    }

    static vk::Device CreateDeviceManual(VpFunctions vp_funcs, vk::Instance instance, vk::PhysicalDevice physical_device, DeviceSettings device_settings,
        VulkanSettings vk_settings, std::span<const vk::DeviceQueueCreateInfo> queue_infos, Vk::DeviceFeatures &out_features, vk::AllocationCallbacks *allocation_callbacks) {
        vk::StructureChain<
            vk::PhysicalDeviceFeatures2,
            vk::PhysicalDeviceVulkan11Features,
            vk::PhysicalDeviceVulkan12Features,
            vk::PhysicalDeviceVulkan13Features,
            vk::PhysicalDeviceVulkan14Features,
            vk::PhysicalDeviceConditionalRenderingFeaturesEXT,
            vk::PhysicalDeviceDescriptorBufferFeaturesEXT,
            vk::PhysicalDeviceMeshShaderFeaturesEXT,
            vk::PhysicalDeviceRayQueryFeaturesKHR,
            vk::PhysicalDeviceFragmentShadingRateFeaturesKHR,
            vk::PhysicalDeviceRayTracingMaintenance1FeaturesKHR,
            vk::PhysicalDeviceAccelerationStructureFeaturesKHR,
            vk::PhysicalDeviceRayTracingPipelineFeaturesKHR,
            vk::PhysicalDeviceComputeShaderDerivativesFeaturesKHR,
            vk::PhysicalDeviceDescriptorHeapFeaturesEXT,
            vk::PhysicalDeviceShaderUntypedPointersFeaturesKHR,
            vk::PhysicalDevicePageableDeviceLocalMemoryFeaturesEXT,
            vk::PhysicalDeviceMemoryPriorityFeaturesEXT,
            vk::PhysicalDeviceUnifiedImageLayoutsFeaturesKHR,
            vk::PhysicalDeviceMaintenance9FeaturesKHR,
            vk::PhysicalDeviceSwapchainMaintenance1FeaturesKHR,
            vk::PhysicalDeviceRayTracingInvocationReorderFeaturesEXT,
            vk::PhysicalDeviceOpacityMicromapFeaturesEXT,
            vk::PhysicalDeviceMutableDescriptorTypeFeaturesEXT
        > chain;
        auto& f2 = chain.get<vk::PhysicalDeviceFeatures2>();

        auto available = physical_device.enumerateDeviceExtensionProperties().value;
        auto hasExt = [&](const std::string& name) {
            return std::any_of(available.begin(), available.end(), [&](auto& a) {
                return name == a.extensionName; });
        };

        std::vector<const char *> optional_blocks;

        {
            for (const char *b : c_Optional_Blocks) {
                const std::string block_name(b);

                if (block_name == "DescriptorHeap") {
                    out_features.descriptor_heap = !vk_settings.no_descriptor_heap;
                    if (vk_settings.no_descriptor_heap) continue;
                }
                else if (block_name == "PageableDeviceLocalMemory") {
                    out_features.pageable_device_local_memory = !vk_settings.no_pageable_device_local_memory;
                    if (vk_settings.no_pageable_device_local_memory) continue;
                }
                else if (block_name == "UnifiedImageLayouts") {
                    out_features.unified_image_layouts = !vk_settings.no_unified_image_layouts;
                    if (vk_settings.no_unified_image_layouts) continue;
                }
                else if (block_name == "Maintenance9") {
                    out_features.maintenance9 = !vk_settings.no_maintenance9;
                    if (vk_settings.no_maintenance9) continue;
                }
                else if (block_name == "InputOutput16") {
                    out_features.input_output_16 = !vk_settings.no_input_output_16;
                    if (vk_settings.no_input_output_16) continue;
                }
                else if (block_name == "SwapchainMaintenance1") {
                    out_features.swapchain_maintenance1 = !vk_settings.no_swapchain_maintenance1;
                    if (vk_settings.no_swapchain_maintenance1) continue;
                }

                optional_blocks.push_back(b);
            }
        }

        std::set<std::string> ext_set;

        for (const char* b : c_Required_Blocks) {
            vpGetProfileFeatures(VpFunctions{}, &c_Vp_Profile, b, &f2);
            for (auto& e : BlockDeviceExts(vp_funcs, c_Vp_Profile, b)) ext_set.insert(e);
        }

        for (const char* b : optional_blocks) {
            auto exts = BlockDeviceExts(vp_funcs, c_Vp_Profile, b);
            if (!std::all_of(exts.begin(), exts.end(), hasExt)) continue;
            vpGetProfileFeatures(VpFunctions{}, &c_Vp_Profile, b, &f2);
            for (auto& e : exts) ext_set.insert(e);
        }

        auto sup = physical_device.getFeatures2<vk::PhysicalDeviceFeatures2,
                                    vk::PhysicalDeviceVulkan11Features>();

        chain.get<vk::PhysicalDeviceVulkan11Features>().storageInputOutput16 =
            !vk_settings.no_input_output_16 && sup.get<vk::PhysicalDeviceVulkan11Features>().storageInputOutput16;

        std::vector<const char*> extension_names;
        for (auto& e : ext_set) extension_names.push_back(e.c_str());

        const auto device_create_info
            = vk::DeviceCreateInfo{}
                .setPNext(&f2)
                .setQueueCreateInfos(queue_infos)
                .setPEnabledExtensionNames(extension_names)
                ;

        const auto device_or_res = physical_device.createDevice(device_create_info, allocation_callbacks);
        return device_or_res.has_value() ? device_or_res.value : VK_NULL_HANDLE;
    }

    [[nodiscard]] ResultOr<Device *> CreateVulkanDevice(const DeviceInfo &device_info, DeviceSettings device_settings, const VulkanSettings &vk_settings) noexcept {
        return new Vk::Device(device_info, device_settings, vk_settings);
    }

    [[nodiscard]] static std::vector<VpBlockProperties> GetSupportedBlocks(std::span<const VpBlockProperties> prop, bool is_supported) {
        if (is_supported)
            return std::vector(prop.begin(), prop.end());

        std::vector<VpBlockProperties> out;

        for (const auto &block_props : c_Vp_Profile_Capabilities) {
            b8 is_unsupported{false};
            for (const auto &unsupported_block : prop)
                if (std::string(block_props.blockName) == unsupported_block.blockName)
                    is_unsupported = true;

            if (!is_unsupported)
                out.emplace_back(block_props);
        }

        return out;
    }

    [[nodiscard]] static VpFunctions CreateVpFunctions(vk::detail::DynamicLoader &dyn_loader) {
        VpFunctionsCreateInfo create_info{};
        create_info.GetInstanceProcAddr                     = dyn_loader.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
        create_info.EnumerateInstanceVersion                = dyn_loader.getProcAddress<PFN_vkEnumerateInstanceVersion>("vkEnumerateInstanceVersion");
        create_info.EnumerateInstanceExtensionProperties    = dyn_loader.getProcAddress<PFN_vkEnumerateInstanceExtensionProperties>("vkEnumerateInstanceExtensionProperties");
        create_info.EnumerateDeviceExtensionProperties      = dyn_loader.getProcAddress<PFN_vkEnumerateDeviceExtensionProperties>("vkEnumerateDeviceExtensionProperties");
        create_info.CreateInstance                          = dyn_loader.getProcAddress<PFN_vkCreateInstance>("vkCreateInstance");
        create_info.CreateDevice                            = dyn_loader.getProcAddress<PFN_vkCreateDevice>("vkCreateDevice");
        create_info.GetPhysicalDeviceFeatures2              = dyn_loader.getProcAddress<PFN_vkGetPhysicalDeviceFeatures2>("vkGetPhysicalDeviceFeatures2");
        create_info.GetPhysicalDeviceProperties2            = dyn_loader.getProcAddress<PFN_vkGetPhysicalDeviceProperties2>("vkGetPhysicalDeviceProperties2");
        create_info.GetPhysicalDeviceFormatProperties2      = dyn_loader.getProcAddress<PFN_vkGetPhysicalDeviceFormatProperties2>("vkGetPhysicalDeviceFormatProperties2");
        create_info.GetPhysicalDeviceQueueFamilyProperties2 = dyn_loader.getProcAddress<PFN_vkGetPhysicalDeviceQueueFamilyProperties2>("vkGetPhysicalDeviceQueueFamilyProperties2");

        VpFunctions functions = VK_NULL_HANDLE;
        auto result = vpCreateFunctions(&create_info, nullptr, &functions);
        if (result != VK_SUCCESS) return {};

        return functions;
    }

    [[nodiscard]] static std::vector<const char *> GetSurfaceExtensions(std::span<const vk::ExtensionProperties> instance_extensions) {
        std::vector<const char *> out;

        for (const auto &extension : instance_extensions) {
            const auto extension_name = std::string(extension.extensionName);

            if (extension_name == "VK_EXT_headless_surface")
                out.emplace_back("VK_EXT_headless_surface");
            else if (extension_name == "VK_KHR_win32_surface")
                out.emplace_back("VK_KHR_win32_surface");
            else if (extension_name == "VK_KHR_wayland_surface")
                out.emplace_back("VK_KHR_wayland_surface");
            else if (extension_name == "VK_KHR_xcb_surface")
                out.emplace_back("VK_KHR_xcb_surface");
            else if (extension_name == "VK_KHR_xlib_surface")
                out.emplace_back("VK_KHR_xlib_surface");
        }

        return out;
    }

    struct QueryDispatcher {
        constexpr u32 getVkHeaderVersion() const noexcept { return VK_HEADER_VERSION; }

        #define DEFINE_VK_FUNC(name) PFN_##name name
        #define SET_VK_FUNC(name) name = dyn_loader.getProcAddress<PFN_##name>(#name)

        QueryDispatcher(vk::detail::DynamicLoader &dyn_loader) {
            SET_VK_FUNC(vkEnumerateInstanceExtensionProperties);
            SET_VK_FUNC(vkEnumeratePhysicalDevices);
            SET_VK_FUNC(vkGetPhysicalDeviceMemoryProperties);
            SET_VK_FUNC(vkGetPhysicalDeviceProperties2);
            SET_VK_FUNC(vkDestroyInstance);
        }
        DEFINE_VK_FUNC(vkEnumerateInstanceExtensionProperties);
        DEFINE_VK_FUNC(vkEnumeratePhysicalDevices);
        DEFINE_VK_FUNC(vkGetPhysicalDeviceMemoryProperties);
        DEFINE_VK_FUNC(vkGetPhysicalDeviceProperties2);
        DEFINE_VK_FUNC(vkDestroyInstance);

        #undef DEFINE_VK_FUNC
        #undef SET_VK_FUNC
    };

    [[nodiscard]] static DeviceInfo GetDeviceInfo(vk::PhysicalDevice device, std::span<const VpBlockProperties> block_properties, QueryDispatcher &query_dispatcher) {
        DeviceInfo device_info_out{};

        {
            vk::PhysicalDeviceVulkan13Properties vk13{};
            vk::PhysicalDeviceVulkan12Properties vk12{};
            vk12.pNext = &vk13;
            vk::PhysicalDeviceVulkan11Properties vk11{};
            vk11.pNext = &vk12;
            vk::PhysicalDeviceProperties2 properties{};
            properties.pNext = &vk11;
            device.getProperties2(&properties, query_dispatcher);

            switch (properties.properties.deviceType) {
                case vk::PhysicalDeviceType::eOther: device_info_out.features.device_type = DeviceType::eUnknown; break;
                case vk::PhysicalDeviceType::eIntegratedGpu: device_info_out.features.device_type = DeviceType::eIntegred; break;
                case vk::PhysicalDeviceType::eDiscreteGpu: device_info_out.features.device_type = DeviceType::eDiscrete; break;
                case vk::PhysicalDeviceType::eVirtualGpu: device_info_out.features.device_type = DeviceType::eVirtual; break;
                case vk::PhysicalDeviceType::eCpu: device_info_out.features.device_type = DeviceType::eCpu; break;
            }

            if (device_info_out.features.device_type == DeviceType::eDiscrete) {
                const auto memory_properties = device.getMemoryProperties(query_dispatcher);
                for (const auto mem_type : memory_properties.memoryTypes)
                    if (mem_type.propertyFlags & vk::MemoryPropertyFlagBits::eDeviceLocal | vk::MemoryPropertyFlagBits::eHostVisible)
                        device_info_out.features.has_rebar |= (memory_properties.memoryHeaps[mem_type.heapIndex].size > 1 << 30); // 1GB
            }

            device_info_out.device_uuid = vk11.deviceUUID;
            device_info_out.driver_uuid = vk11.driverUUID;
            device_info_out.properties.name = properties.properties.deviceName.data();

            switch (properties.properties.vendorID) {
                case 0x10DE: device_info_out.properties.vendor = GpuVendor::eNvidia; break;
                case 0x1002: device_info_out.properties.vendor = GpuVendor::eAmd; break;
                case 0x8086: device_info_out.properties.vendor = GpuVendor::eIntel; break;
                case 0x5143: device_info_out.properties.vendor = GpuVendor::eQualcomm; break;
                default: device_info_out.properties.vendor = GpuVendor::eUnknown; break;
            }

            device_info_out.properties.subgroup_size = vk11.subgroupSize;
            device_info_out.properties.min_subgroup_size = vk13.minSubgroupSize;
            device_info_out.properties.max_subgroup_size = vk13.maxSubgroupSize;
        }

        {
            std::set<std::string> blocks;
            for (const auto &prop : block_properties)
                blocks.emplace(std::string(prop.blockName));

            device_info_out.features.mesh_and_task_shader_derivatives
                = blocks.contains("MeshAndTaskShaderDerivatives");

            device_info_out.features.shader_stencil_export
                = blocks.contains("ShaderStecilExport");

            device_info_out.features.ray_tracing_invocation_reorder
                = blocks.contains("RayTracingInvocationReorder");

            device_info_out.features.opacity_micromap
                = blocks.contains("OpacityMicromap");
        }

        return device_info_out;
    }

    std::vector<DeviceInfo> QuerySupportedVulkanDevices() noexcept {
        vk::detail::DynamicLoader dyn_loader;
        QueryDispatcher query_dispatcher(dyn_loader);

        const auto vp_functions = CreateVpFunctions(dyn_loader);

        VkBool32 supported{};

        u32 block_count{};
        vpGetInstanceProfileVariantsSupport(vp_functions, nullptr, &c_Vp_Profile, &supported, &block_count, nullptr);
        std::vector<VpBlockProperties> block_properties(block_count);
        vpGetInstanceProfileVariantsSupport(vp_functions, nullptr, &c_Vp_Profile, &supported, &block_count, block_properties.data());

        const auto supported_blocks = GetSupportedBlocks(block_properties, supported);
        // if instance has no surface ext return null
        {
            const auto extensions = vk::enumerateInstanceExtensionProperties(nullptr, query_dispatcher).value;

            auto surface_exts = GetSurfaceExtensions(extensions);

            if (surface_exts.empty()) return {};
        }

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

        VpInstanceCreateInfo vp_instance_create_info{};
        vp_instance_create_info.pCreateInfo = reinterpret_cast<const VkInstanceCreateInfo *>(&instance_create_info);
        vp_instance_create_info.enabledProfileBlockCount = supported_blocks.size();
        vp_instance_create_info.pEnabledProfileBlocks = supported_blocks.data();

        vk::Instance instance;
        auto result = vpCreateInstance(vp_functions, &vp_instance_create_info, nullptr, reinterpret_cast<VkInstance *>(&instance));
        if (result != VK_SUCCESS) return {};

        std::vector<DeviceInfo> device_infos;
        const auto devices = instance.enumeratePhysicalDevices(query_dispatcher).value;

        for (const auto device : devices) {
            u32 device_block_count{};
            vpGetPhysicalDeviceProfileVariantsSupport(vp_functions, instance, device, &c_Vp_Profile, &supported, &device_block_count, nullptr);
            std::vector<VpBlockProperties> device_block_properties(device_block_count);
            vpGetPhysicalDeviceProfileVariantsSupport(vp_functions, instance, device, &c_Vp_Profile, &supported, &device_block_count, device_block_properties.data());

            const auto supported_device_blocks = GetSupportedBlocks(device_block_properties, supported);

            {
                b8 is_supported{false};
                for (const auto &block : device_block_properties)
                    if (std::string(block.blockName) == "Baseline") is_supported = true;

                if (is_supported) continue;
            }

            device_infos.emplace_back(
                GetDeviceInfo(device, supported_device_blocks, query_dispatcher)
            );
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
        // constexpr auto unnecessary_messages = std::array{306759332, 2132353751, 2132353751, -2030147807, 601872502, 615892639, 1734198062};
        // for (const i32 i : unnecessary_messages)
        //     if (callback_data->messageIdNumber == i) return vk::False;

        if (user_data) {
            MessageSeverity severity{};

            if (message_severity & vk::DebugUtilsMessageSeverityFlagBitsEXT::eError)
                severity = MessageSeverity::eError;
            else if (message_severity & vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning)
                severity = MessageSeverity::eWarning;
            else
                severity = MessageSeverity::eInfo;

            const auto &callback = *reinterpret_cast<DebugCallbackFn *>(user_data);
            callback(severity, MessageCatagory::eGraphicsBackend, static_cast<MessageID>(callback_data->messageIdNumber), callback_data->pMessage);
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
        const auto vp_functions = CreateVpFunctions(m_dl);

        CreateInstance(vp_functions);
        CreateDevice(vp_functions);
        CreateVmaAllocator();
        CreateDescriptorManager();
        CreateSlangSession();

        return Result::eSuccess;
    }

    Result Device::IWaitIdle() noexcept {
        if (GetDevice().waitIdle() != vk::Result::eSuccess)
            return Result::eUnknown;
        return Result::eSuccess;
    }

    void Device::CreateInstance(const VpFunctions &vp_functions) noexcept {
        std::vector<const char *> extensions;
        std::vector<const char *> layers;

        VkBool32 supported{};

        u32 block_count{};
        vpGetInstanceProfileVariantsSupport(vp_functions, nullptr, &c_Vp_Profile, &supported, &block_count, nullptr);
        std::vector<VpBlockProperties> block_properties(block_count);
        vpGetInstanceProfileVariantsSupport(vp_functions, nullptr, &c_Vp_Profile, &supported, &block_count, block_properties.data());
        auto supported_blocks = GetSupportedBlocks(block_properties, supported);

        extensions.insert_range(extensions.end(), GetSurfaceExtensions(vk::enumerateInstanceExtensionProperties(nullptr).value));

        for (const auto *ext : extensions) {
            const std::string name(ext);

            if (name == "VK_EXT_headless_surface")
                m_vk_device_features.headless_surface = true;
            else if (name == "VK_KHR_win32_surface")
                m_vk_device_features.win32_surface = true;
            else if (name == "VK_KHR_wayland_surface")
                m_vk_device_features.wayland_surface = true;
            else if (name == "VK_KHR_xcb_surface")
                m_vk_device_features.xcb_surface = true;
            else if (name == "VK_KHR_xlib_surface")
                m_vk_device_features.xlib_surface = true;
        }

        const auto debug_utils_it = std::ranges::find_if(supported_blocks,
                [] (const auto &block) {
                    return std::string(block.blockName) == "DebugUtils";
                });

        if (GetSettings().api_validation_layer) {
            if (debug_utils_it == supported_blocks.end()) return;

            b8 validation_layer_supported;
            for (const auto &prop : vk::enumerateInstanceLayerProperties().value)
                if (std::string(prop.layerName) == "VK_LAYER_KHRONOS_validation") validation_layer_supported = true;

            if (!validation_layer_supported) return;

            layers.emplace_back("VK_LAYER_KHRONOS_validation");
        }
        else {
            supported_blocks.erase(debug_utils_it);
        }

        const auto app_info
            = vk::ApplicationInfo{}
                .setApplicationVersion(VK_MAKE_VERSION(0, 1, 0))
                .setEngineVersion(VK_MAKE_VERSION(0, 1, 0))
                .setApiVersion(VK_API_VERSION_1_4)
                .setPEngineName("DnmEngine")
                .setPApplicationName("SomeGame")
                ;

        auto enabled_features = std::vector{
            // TODO: my gpu crached when best practices enabled(, and validation layer)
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

        VpInstanceCreateInfo vp_instance_create_info{};
        vp_instance_create_info.pCreateInfo = reinterpret_cast<const VkInstanceCreateInfo *>(&instance_create_info);
        vp_instance_create_info.enabledProfileBlockCount = supported_blocks.size();
        vp_instance_create_info.pEnabledProfileBlocks = supported_blocks.data();

        auto result = vpCreateInstance(vp_functions, &vp_instance_create_info, TO_C_CONST_PTR(*GetAllocationCallbacks()), reinterpret_cast<VkInstance *>(&m_instance));
        if (result != VK_SUCCESS) return;

        VULKAN_HPP_DEFAULT_DISPATCHER.init(m_instance);

        if (GetSettings().api_validation_layer) {
            const auto debug_messenger_or_res = m_instance.createDebugUtilsMessengerEXT(debug_create_info, GetAllocationCallbacks());
            if (debug_messenger_or_res.result != vk::Result::eSuccess) {
                Message(MessageSeverity::eError, MessageCatagory::eRHI, MessageID{0}, "Failed to create debug messenger");
                return;
            }
            m_debug_messenger = debug_messenger_or_res.value;
        }
    }

    void Device::CreateDevice(const VpFunctions &vp_functions) noexcept {
        for (const auto device : m_instance.enumeratePhysicalDevices().value) {
            vk::PhysicalDeviceVulkan11Properties vk11{};
            vk::PhysicalDeviceProperties2 properties{};
            properties.pNext = &vk11;
            device.getProperties2(&properties);

            if (vk11.deviceUUID == m_device_info.device_uuid) {
                m_physical_device = device;
                break;
            }
        }

        if (m_physical_device == VK_NULL_HANDLE) return;

        {
            const vk::SampleCountFlags supported_samples = m_physical_device.getProperties().limits.framebufferColorSampleCounts;

            m_vk_device_properties.sample_map[int(SampleCount::e1)] = vk::SampleCountFlagBits::e1;
            m_vk_device_properties.sample_map[int(SampleCount::e2)] = vk::SampleCountFlagBits::e1;
            m_vk_device_properties.sample_map[int(SampleCount::e4)] = vk::SampleCountFlagBits::e1;
            m_vk_device_properties.sample_map[int(SampleCount::e8)] = vk::SampleCountFlagBits::e1;

            if (vk::SampleCountFlagBits::e2 & supported_samples)
                m_vk_device_properties.sample_map[int(SampleCount::e2)] = vk::SampleCountFlagBits::e2;
            else if (vk::SampleCountFlagBits::e4 & supported_samples)
                m_vk_device_properties.sample_map[int(SampleCount::e2)] = vk::SampleCountFlagBits::e4;

            if (vk::SampleCountFlagBits::e4 & supported_samples)
                m_vk_device_properties.sample_map[int(SampleCount::e4)] = vk::SampleCountFlagBits::e4;
            else if (vk::SampleCountFlagBits::e8 & supported_samples)
                m_vk_device_properties.sample_map[int(SampleCount::e4)] = vk::SampleCountFlagBits::e8;
            else if (vk::SampleCountFlagBits::e2 & supported_samples)
                m_vk_device_properties.sample_map[int(SampleCount::e4)] = vk::SampleCountFlagBits::e2;

            if (vk::SampleCountFlagBits::e8 & supported_samples)
                m_vk_device_properties.sample_map[int(SampleCount::e8)] = vk::SampleCountFlagBits::e8;
            else if (vk::SampleCountFlagBits::e4 & supported_samples)
                m_vk_device_properties.sample_map[int(SampleCount::e8)] = vk::SampleCountFlagBits::e4;
            else if (vk::SampleCountFlagBits::e2 & supported_samples)
                m_vk_device_properties.sample_map[int(SampleCount::e8)] = vk::SampleCountFlagBits::e2;

            //?
            m_vk_device_properties.pipeline_cache_uuid = m_physical_device.getProperties().pipelineCacheUUID;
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
            m_queue_families[static_cast<u32>(QueueType::eCompute)] = -1;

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

        m_device = CreateDeviceManual(vp_functions, m_instance, m_physical_device, m_settings, m_vk_settings, queues, m_vk_device_features, GetAllocationCallbacks());

        {
			m_queues[static_cast<u32>(QueueType::eGeneral)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eGeneral)], 0);

			// if compute queue has own family
			if (m_queue_families[static_cast<u32>(QueueType::eCompute)] != m_queue_families[static_cast<u32>(QueueType::eGeneral)]) {
				m_queues[static_cast<u32>(QueueType::eCompute)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eCompute)], 0);
				// Terminal::Info(StringHelper::GetTypeName(this), "Compute queue uses own family, index: {} ", m_queue_families[static_cast<u32>(QueueType::eCompute)]);
			}
			else if (general_queue_create_info.queueCount > 1) {
				m_queues[static_cast<u32>(QueueType::eCompute)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eCompute)], 1);
				// Terminal::Info(StringHelper::GetTypeName(this), "Compute queue uses graphics queue family");
			}
			else {
				m_queues[static_cast<u32>(QueueType::eCompute)] = m_queues[static_cast<u32>(QueueType::eGeneral)];
				// Terminal::Info(StringHelper::GetTypeName(this), "Compute queue same with graphics queue");
			}

			if (m_queue_families[static_cast<u32>(QueueType::eCopy)] == m_queue_families[static_cast<u32>(QueueType::eGeneral)]) {
				if (general_queue_create_info.queueCount > 1) {
					m_queues[static_cast<u32>(QueueType::eCopy)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eGeneral)], 1);
					// Terminal::Info(StringHelper::GetTypeName(this), "Transfer queue uses graphics queue family");
				}
				else {
					m_queues[static_cast<u32>(QueueType::eCopy)] = m_queues[static_cast<u32>(QueueType::eGeneral)];
					// Terminal::Info(StringHelper::GetTypeName(this), "Transfer queue same with graphics queue");
				}
			}
			else if (m_queue_families[static_cast<u32>(QueueType::eCopy)] == m_queue_families[static_cast<u32>(QueueType::eCompute)]) {
				if (compute_queue_create_info.queueCount > 1) {
					m_queues[static_cast<u32>(QueueType::eCopy)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eCompute)], 1);
					// Terminal::Info(StringHelper::GetTypeName(this), "Transfer queue uses compute queue family");
				}
				else {
					m_queues[static_cast<u32>(QueueType::eCopy)] = m_queues[static_cast<u32>(QueueType::eCompute)];
					// Terminal::Info(StringHelper::GetTypeName(this), "Transfer queue same with compute queue");
				}
			}
			else /* transfer queue has own family */ {
				m_queues[static_cast<u32>(QueueType::eCopy)] = m_device.getQueue(m_queue_families[static_cast<u32>(QueueType::eCopy)], 0);
				// Terminal::Info(StringHelper::GetTypeName(this), "Transfer queue uses own family, index: {} ", m_queue_families[static_cast<u32>(QueueType::eCopy)]);
			}
		}

        SET_DEBUG_NAME_VK_OBJECT(GetDevice(), m_queues[static_cast<u32>(QueueType::eGeneral)], "general queue");
        SET_DEBUG_NAME_VK_OBJECT(GetDevice(), m_queues[static_cast<u32>(QueueType::eCompute)], "compute queue");
        SET_DEBUG_NAME_VK_OBJECT(GetDevice(), m_queues[static_cast<u32>(QueueType::eCopy)], "copy queue");

        {
            void *p_next{};
            vk::PhysicalDeviceDescriptorHeapPropertiesEXT descriptor_heap_properties{};
            if (m_vk_device_features.descriptor_heap)
                ADD_P_NEXT(descriptor_heap_properties);

            vk::PhysicalDeviceDescriptorBufferPropertiesEXT descriptor_buffer_properties{};
            ADD_P_NEXT(descriptor_buffer_properties);

            vk::PhysicalDeviceProperties2 properties_chain{};
            ADD_P_NEXT(properties_chain);

            auto &properties10 = properties_chain.properties;
            m_physical_device.getProperties2(&properties_chain);

            m_vk_device_properties.resource_descriptor_size = std::max(
                {descriptor_buffer_properties.storageImageDescriptorSize,
                    descriptor_buffer_properties.sampledImageDescriptorSize,
                    descriptor_buffer_properties.uniformBufferDescriptorSize});
            m_vk_device_properties.sampler_descriptor_size = descriptor_buffer_properties.samplerDescriptorSize;

            const auto align = [] (u32 val, u32 align) {
                return (val + align - 1) & ~(align - 1);
            };

            if (m_vk_device_features.descriptor_heap) {
                m_vk_device_properties.resource_descriptor_size_for_heap
                    = align(std::max(descriptor_heap_properties.bufferDescriptorSize, descriptor_heap_properties.imageDescriptorSize), std::max(descriptor_heap_properties.bufferDescriptorAlignment, descriptor_heap_properties.imageDescriptorAlignment));
                m_vk_device_properties.sampler_descriptor_size_for_heap = descriptor_heap_properties.samplerDescriptorSize;
                m_vk_device_properties.resource_heap_min_reserve = descriptor_heap_properties.minResourceHeapReservedRange;
                m_vk_device_properties.sampler_heap_min_reserve = descriptor_heap_properties.minSamplerHeapReservedRange;
                m_vk_device_properties.resource_heap_alignment = descriptor_heap_properties.resourceHeapAlignment;
                m_vk_device_properties.sampler_heap_alignment = descriptor_heap_properties.samplerHeapAlignment;
            }
        }

        VULKAN_HPP_DEFAULT_DISPATCHER.init(m_device);
    }

    void Device::CreateVmaAllocator() noexcept {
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

        vmaCreateAllocator(&create_info, &m_vma_allocator);
    }

    void Device::CreateDescriptorManager() noexcept {
        if (m_vk_device_features.descriptor_heap) {
            const auto manager_or_result = DescriptorManagerHeap::Create(*this);
            if (!manager_or_result) {
                Message(MessageSeverity::eError, MessageCatagory::eRHI, MessageID{0}, "Failed to create descriptor manager");
                return;
            }
            m_descriptor_manager = manager_or_result.value();
        }
        else {
            const auto manager_or_result = DescriptorManagerBuffer::Create(*this);
            if (!manager_or_result) {
                Message(MessageSeverity::eError, MessageCatagory::eRHI, MessageID{0}, "Failed to create descriptor manager");
                return;
            }
            m_descriptor_manager = manager_or_result.value();
        }
    }

    void Device::CreateSlangSession() noexcept {
        slang::createGlobalSession(&m_compiler_global_session);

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
            options.emplace_back(slang::CompilerOptionEntry {
                slang::CompilerOptionName::Capability,
                { slang::CompilerOptionValueKind::Int, m_compiler_global_session->findCapability("spvDescriptorHeapEXT") }
            });

            options.emplace_back(slang::CompilerOptionEntry {
                slang::CompilerOptionName::SPIRVResourceHeapStride,
                { slang::CompilerOptionValueKind::Int, static_cast<int32_t>(m_vk_device_properties.resource_descriptor_size_for_heap) }
            });

            options.emplace_back(slang::CompilerOptionEntry {
                slang::CompilerOptionName::SPIRVSamplerHeapStride,
                { slang::CompilerOptionValueKind::Int, static_cast<int32_t>(m_vk_device_properties.sampler_descriptor_size_for_heap) }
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
            usage_flags |= vk::BufferUsageFlagBits::eUniformBuffer;
        if (desc.flags.Has(BufferFlagBit::eCopySrc))
            usage_flags |= vk::BufferUsageFlagBits::eTransferSrc;
        if (desc.flags.Has(BufferFlagBit::eCopyDst))
            usage_flags |= vk::BufferUsageFlagBits::eTransferDst;

        const auto create_info
            = vk::BufferCreateInfo{}
                .setSize(desc.size)
                .setUsage(usage_flags)
                .setSharingMode(vk::SharingMode::eConcurrent)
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
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create buffer, vk::Result: {}", vk::to_string(vk::Result(res))));
            return std::unexpected{Vk_To(vk::Result(res))};
        }

        u8 *const mapped_ptr = (desc.host_memory_usage != HostMemoryAccess::eNone) ? static_cast<u8 *>(alloc_info.pMappedData) : nullptr;
        const u64 device_address = (create_info.usage & vk::BufferUsageFlagBits::eShaderDeviceAddress) ? GetDevice().getBufferAddress(buffer) : u64{};

        return new Buffer(*this, desc, buffer, alloc, mapped_ptr, device_address);
    }
    ResultOr<DnmRHI::Image *> Device::ICreateImage(const ImageDesc &desc) noexcept {
        VmaAllocationCreateInfo alloc_create_info{};
        alloc_create_info.usage = VMA_MEMORY_USAGE_AUTO;

        vk::ImageCreateFlags flags{};
        if ((desc.type == DnmRHI::ImageType::e2D) && (desc.extent.depth % 6) == 0) flags |= vk::ImageCreateFlagBits::eCubeCompatible;
        if (desc.type == DnmRHI::ImageType::e3D) flags |= vk::ImageCreateFlagBits::e2DArrayCompatible;

        std::set<u32> queue_families_set;
        if (desc.flags.Has(DnmRHI::ImageFlagBit::eGeneralQueue)) queue_families_set.emplace(GetGeneralQueueFamilyIndex());
        if (desc.flags.Has(DnmRHI::ImageFlagBit::eComputeQueue)) queue_families_set.emplace(GetComputeQueueFamilyIndex());
        if (desc.flags.Has(DnmRHI::ImageFlagBit::eCopyQueue)) queue_families_set.emplace(GetCopyQueueFamilyIndex());

        std::vector<u32> queue_families(queue_families_set.begin(), queue_families_set.end());

        const auto image_create_info
            = vk::ImageCreateInfo{}
                .setImageType(To_Vk(desc.type))
                .setFormat(To_Vk(desc.format))
                .setInitialLayout(vk::ImageLayout::eUndefined)
                .setExtent({desc.extent.width, desc.extent.height, desc.type == DnmRHI::ImageType::e3D ? desc.extent.depth : 1u})
                .setMipLevels(desc.mipmap_count)
                .setArrayLayers(desc.type != DnmRHI::ImageType::e3D ? desc.extent.depth : 1)
                .setSamples(GetSamples(desc.sample_count))
                .setTiling(vk::ImageTiling::eOptimal)
                .setUsage(To_Vk(desc.flags, IsColorFormat(desc.format)))
                .setSharingMode((queue_families_set.size() > 1) ? vk::SharingMode::eConcurrent : vk::SharingMode::eExclusive)
                .setQueueFamilyIndices(queue_families)
                ;

        vk::Image image{};
        VmaAllocation allocation{};
        const auto res = vmaCreateImage(GetAllocator(), TO_C_CONST_PTR(image_create_info), &alloc_create_info, TO_C_PTR(image), &allocation, nullptr);

        if (res != VK_SUCCESS) {
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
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
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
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
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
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
            const auto *shader_header = DnmRHI::GetShaderByteCodeHeader(*shader);
            const auto shader_byte_code = shader_header->GetShaderByteCode();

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
                .setRasterizationSamples(GetSamples(desc.rasterization_state.sample_count))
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
                .setStencilAttachmentFormat(To_Vk(desc.depth_stencil_state.attachment_format))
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
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create graphics pipeline, vk::Result: {}", vk::to_string(pipeline_or_result.result)));
            return std::unexpected{Vk_To(pipeline_or_result.result)};
        }

        if (!desc.name.empty()) SET_DEBUG_NAME_VK_OBJECT(GetDevice(), pipeline_or_result.value, desc.name.data());

        return new GraphicsPipeline(*this, desc, pipeline_or_result.value);
    }
    ResultOr<DnmRHI::ComputePipeline *> Device::ICreateComputePipeline(const ComputePipelineDesc &desc) noexcept {
        const auto *shader_header = DnmRHI::GetShaderByteCodeHeader(*desc.shader);
        const auto shader_byte_code = shader_header->GetShaderByteCode();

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
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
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
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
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
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to create surface, vk::Result: {}", vk::to_string(surface_or_result.result)));
            return std::unexpected{Vk_To(surface_or_result.result)};
        }

        return new Swapchain(*this, desc, surface_or_result.value);
    }

    ResultOr<DnmRHI::ImageView *> Device::ICreateImageView(const ImageViewDesc &desc) noexcept {
        const auto image_view_create_info = vk::ImageViewCreateInfo{}
                    .setImage(static_cast<Vk::Image *>(desc.image)->GetImage())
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
                Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
                    std::format("Failed to create image view, vk::Result: {}", vk::to_string(image_view_or_result.result)));
                return std::unexpected{Vk_To(image_view_or_result.result)};
            }
            image_view = image_view_or_result.value;
        }

        return new Vk::ImageView(*this, desc, image_view_create_info, image_view);
    }

    Result Device::IWriteUniformBufferDescriptor(u32 index, DnmRHI::Buffer &buffer, BufferSubresource subresource) noexcept {
        const auto result = m_descriptor_manager->WriteUniformBufferDescriptor(index, static_cast<Vk::Buffer &>(buffer), subresource);
        if (result != vk::Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to write uniform buffer descriptor, vk::Result: {}", vk::to_string(result)));
        }
        return Vk_To(result);
    }

    Result Device::IWriteSampledImageDescriptor(u32 index, DnmRHI::ImageView &image_view) noexcept {
        const auto result = m_descriptor_manager->WriteSampledImageDescriptor(index, static_cast<Vk::ImageView &>(image_view));
        if (result != vk::Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to write sampled image descriptor, vk::Result: {}", vk::to_string(result)));
        }
        return Vk_To(result);    
    }

    Result Device::IWriteStorageImageDescriptor(u32 index, DnmRHI::ImageView &image_view) noexcept {
        const auto result = m_descriptor_manager->WriteStorageImageDescriptor(index, static_cast<Vk::ImageView &>(image_view));
        if (result != vk::Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to write storage image descriptor, vk::Result: {}", vk::to_string(result)));
        }
        return Vk_To(result);
    }

    Result Device::IWriteSamplerDescriptor(u32 index, const SamplerDesc &sampler) noexcept {
        const auto result = m_descriptor_manager->WriteSamplerDescriptor(index, sampler);
        if (result != vk::Result::eSuccess) {
            Message(MessageSeverity::eError, MessageCatagory::eGraphicsBackend, MessageID{0}, 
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
                const auto &swapchain = *static_cast<const Vk::Swapchain *>(swapchain_image_info.swapchain);
                const auto vk_image_index = swapchain.GetVkImageIndex();

                const auto swapchain_available_semaphore = swapchain.GetImageAvailableSemaphore()[swapchain_image_info.image_index];
                const auto image_acquired_semaphore = swapchain.GetImageAcquireSemaphores()[swapchain.GetCurrentFrameIndex()];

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
        auto &swapchain = reinterpret_cast<Vk::Swapchain &>(*desc.swapchain);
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
