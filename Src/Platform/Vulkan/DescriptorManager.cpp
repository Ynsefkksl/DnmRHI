#include <DnmRHI/Platform/Vulkan/DescriptorManager.hpp>
#include <DnmRHI/Platform/Vulkan/ToVk.hpp>
#include <DnmRHI/Platform/Vulkan/Buffer.hpp>
#include <DnmRHI/Platform/Vulkan/ImageView.hpp>
#include <DnmRHI/Platform/Vulkan/Image.hpp>
#include <DnmRHI/Utility/Counter.hpp>

namespace DnmRHI::Vk {
    namespace Utility {
        static vk::ResultValue<vk::DescriptorSetLayout> CreateResourceDescriptorSetLayout(Device &device, u32 count) noexcept {
            constexpr auto descriptor_type_list = std::array{
                vk::DescriptorType::eSampledImage,
                vk::DescriptorType::eStorageImage,
                vk::DescriptorType::eUniformBuffer,
            };

            const auto mutable_descriptor_type_list 
                = vk::MutableDescriptorTypeListEXT{}
                    .setDescriptorTypes(descriptor_type_list)
                    ;

            const auto mutable_descriptor_create_info
                = vk::MutableDescriptorTypeCreateInfoEXT{}
                    .setMutableDescriptorTypeLists(mutable_descriptor_type_list)
                    ;

            const auto bindless_binding_flags 
                = vk::DescriptorBindingFlagBits::eUpdateUnusedWhilePending 
                | vk::DescriptorBindingFlagBits::ePartiallyBound;

            const auto binding_flags_create_info
                = vk::DescriptorSetLayoutBindingFlagsCreateInfo{}
                    .setBindingFlags(bindless_binding_flags)
                    .setPNext(&mutable_descriptor_create_info)
                    ;
    
            const auto binding 
                = vk::DescriptorSetLayoutBinding{}
                    .setBinding(0)
                    .setDescriptorType(vk::DescriptorType::eMutableEXT)
                    .setDescriptorCount(count)
                    .setStageFlags(vk::ShaderStageFlagBits::eAll)
                    ;
    
            const vk::DescriptorSetLayoutCreateFlags layout_flags = vk::DescriptorSetLayoutCreateFlagBits::eDescriptorBufferEXT;
    
            const auto create_info
                = vk::DescriptorSetLayoutCreateInfo{}
                    .setBindings(binding)
                    .setFlags(layout_flags)
                    .setPNext(&binding_flags_create_info)
                    ;
    
            return device.GetDevice().createDescriptorSetLayout(create_info, device.GetAllocationCallbacks());
        }

        static vk::ResultValue<vk::DescriptorSetLayout> CreateSamplerDescriptorSetLayout(Device &device, u32 count) noexcept {
            constexpr auto bindless_binding_flags 
                = vk::DescriptorBindingFlagBits::eUpdateUnusedWhilePending 
                | vk::DescriptorBindingFlagBits::ePartiallyBound;
    
            const auto binding_flags_create_info
                = vk::DescriptorSetLayoutBindingFlagsCreateInfo{}
                    .setBindingFlags(bindless_binding_flags)
                    ;
    
            const auto binding 
                = vk::DescriptorSetLayoutBinding{}
                    .setBinding(0)
                    .setDescriptorType(vk::DescriptorType::eSampler)
                    .setDescriptorCount(count)
                    .setStageFlags(vk::ShaderStageFlagBits::eAll)
                    ;
    
            constexpr vk::DescriptorSetLayoutCreateFlags layout_flags = vk::DescriptorSetLayoutCreateFlagBits::eDescriptorBufferEXT;
    
            const auto create_info
                = vk::DescriptorSetLayoutCreateInfo{}
                    .setBindings(binding)
                    .setFlags(layout_flags)
                    .setPNext(&binding_flags_create_info)
                    ;
    
            return device.GetDevice().createDescriptorSetLayout(create_info, device.GetAllocationCallbacks());
        }
    
        static vk::ResultValue<vk::PipelineLayout> CreatePipelineLayout(Device &device, std::span<const vk::DescriptorSetLayout> sets) noexcept {
            const auto push_constant = vk::PushConstantRange{vk::ShaderStageFlagBits::eAll, 0, c_Push_Constant_Size};
    
            const auto create_info
                = vk::PipelineLayoutCreateInfo{}
                    .setPushConstantRanges(push_constant)
                    .setSetLayouts(sets)
                    ;
    
            return device.GetDevice().createPipelineLayout(create_info, device.GetAllocationCallbacks());
        }

        static VkResult CreateBuffer(Device &device, const vk::BufferCreateInfo &create_info, u32 align, DescriptorMemoryInfo &buffer) noexcept {
            VmaAllocationCreateInfo alloc_create_info{};
            alloc_create_info.requiredFlags = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
            alloc_create_info.flags |= VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
            alloc_create_info.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

            VmaAllocationInfo alloc_info;
            const auto res = vmaCreateBufferWithAlignment(device.GetAllocator(), (VkBufferCreateInfo *)&create_info, &alloc_create_info, align, (VkBuffer *)&buffer.buffer, &buffer.allocation, &alloc_info);
            if (res != VK_SUCCESS)
                return res;

            buffer.mapped_ptr = static_cast<u8 *>(alloc_info.pMappedData);
            buffer.device_address = device.GetDevice().getBufferAddress(buffer.buffer);
            return res;
        }
    }

    vk::SamplerCreateInfo DescriptorManager::GetSamplerCreateInfo(const SamplerDesc &sampler) noexcept {
        return vk::SamplerCreateInfo{}
            .setMinFilter(To_Vk(sampler.min_filter_type))
            .setMagFilter(To_Vk(sampler.mag_filter_type))
            .setMipmapMode(sampler.mip_filter_type == FilterType::eLinear ? vk::SamplerMipmapMode::eLinear : vk::SamplerMipmapMode::eNearest)
            .setMipLodBias(sampler.mip_lod_bias)
            .setMaxLod(sampler.max_lod)
            .setMinLod(sampler.min_lod)
            .setCompareOp(To_Vk(sampler.compare_op))
            .setAddressModeU(To_Vk(sampler.address_mode_u))
            .setAddressModeV(To_Vk(sampler.address_mode_v))
            .setAddressModeW(To_Vk(sampler.address_mode_w))
            .setAnisotropyEnable(sampler.anisotropy != 1.f)
            .setMaxAnisotropy(sampler.anisotropy)
            .setCompareEnable(sampler.compare_op != CompareOp::eNone)
            .setBorderColor(vk::BorderColor::eFloatTransparentBlack)
            ;
    }

    DescriptorManager::~DescriptorManager() noexcept {
        vmaDestroyBuffer(m_device.GetAllocator(), (VkBuffer)c_resource_buffer, c_resource_alloc);
        vmaDestroyBuffer(m_device.GetAllocator(), (VkBuffer)c_sampler_buffer, c_sampler_alloc);
    }

    ResultOr<DescriptorManagerBuffer *> DescriptorManagerBuffer::Create(Vk::Device &device) noexcept {
        DescriptorMemoryInfo resource_buffer{};
        DescriptorMemoryInfo sampler_buffer{};

        DescriptorBufferManagerInfo manager_info{};

        vk::PhysicalDeviceDescriptorBufferPropertiesEXT dst_buffer_properties{};
        {
            vk::PhysicalDeviceProperties2 properties2{};
            properties2.pNext = &dst_buffer_properties;
            device.GetPhysicalDevice().getProperties2(&properties2);
        }

        manager_info.samplers = static_cast<vk::Sampler *>(
            ::operator new(device.GetSettings().sampler_count * sizeof(vk::Sampler), std::align_val_t{alignof(vk::Sampler)}, std::nothrow)
        );

        std::fill_n(manager_info.samplers, device.GetSettings().sampler_count, vk::Sampler{});

        {
            const auto layout_or_result = Utility::CreateResourceDescriptorSetLayout(device, device.GetSettings().resource_count);
            if (!layout_or_result.has_value()) {
                device.Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                    std::format("Failed to vkCreateDescriptorSetLayout for resource, vk::Result: {}", vk::to_string(layout_or_result.result)));
                return std::unexpected{Vk_To(layout_or_result.result)};
            }
            manager_info.resource_set_layout = layout_or_result.value;
        }
        {
            const auto layout_or_result = Utility::CreateSamplerDescriptorSetLayout(device, device.GetSettings().sampler_count);
            if (!layout_or_result.has_value()) {
                device.Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                    std::format("Failed to vkCreateDescriptorSetLayout for sampler, vk::Result: {}", vk::to_string(layout_or_result.result)));
                return std::unexpected{Vk_To(layout_or_result.result)};
            }
            manager_info.sampler_set_layout = layout_or_result.value;
        }
        manager_info.resource_descriptor_size = std::max({dst_buffer_properties.uniformBufferDescriptorSize, dst_buffer_properties.storageImageDescriptorSize, dst_buffer_properties.sampledImageDescriptorSize});
        manager_info.sampler_descriptor_size = dst_buffer_properties.samplerDescriptorSize;
        SET_DEBUG_NAME_VK_OBJECT(device.GetDevice(), manager_info.resource_set_layout, "ResourceSetLayout");
        SET_DEBUG_NAME_VK_OBJECT(device.GetDevice(), manager_info.sampler_set_layout, "SamplerSetLayout");

        const auto layouts = std::array{manager_info.sampler_set_layout, manager_info.resource_set_layout};
        {
            const auto layout_or_result = Utility::CreatePipelineLayout(device, layouts);
            if (!layout_or_result.has_value()) {
                device.Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                    std::format("Failed to vkCreatePipelineLayout, vk::Result: {}", vk::to_string(layout_or_result.result)));
                return std::unexpected{Vk_To(layout_or_result.result)};
            }
            manager_info.pipeline_layout = layout_or_result.value;
        }
        SET_DEBUG_NAME_VK_OBJECT(device.GetDevice(), manager_info.pipeline_layout, "GlobalPipelineLayout");

        auto buff_create_info 
            = vk::BufferCreateInfo{}
                .setSharingMode(vk::SharingMode::eExclusive)
                .setSize(device.GetDevice().getDescriptorSetLayoutSizeEXT(manager_info.resource_set_layout))
                .setUsage(vk::BufferUsageFlagBits::eResourceDescriptorBufferEXT | vk::BufferUsageFlagBits::eShaderDeviceAddress)
                ;
    
        VkResult res;
        res = Utility::CreateBuffer(device, buff_create_info, 16, resource_buffer);
        if (res != VK_SUCCESS) {
            device.Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to vmaCreateBufferWithAlignment for resource buffer, vk::Result: {}", vk::to_string(vk::Result(res))));
            return std::unexpected(Vk_To(vk::Result(res)));
        }

        SET_DEBUG_NAME_VK_OBJECT(device.GetDevice(), resource_buffer.buffer, "ResourceDescriptorBuffer");

        buff_create_info 
                .setSize(device.GetDevice().getDescriptorSetLayoutSizeEXT(manager_info.sampler_set_layout))
                .setUsage(vk::BufferUsageFlagBits::eSamplerDescriptorBufferEXT | vk::BufferUsageFlagBits::eShaderDeviceAddress)
                ;
                
        res = Utility::CreateBuffer(device, buff_create_info, 16, sampler_buffer);
        if (res != VK_SUCCESS) {
            device.Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to vmaCreateBufferWithAlignment for resource buffer, vk::Result: {}", vk::to_string(vk::Result(res))));
            return std::unexpected(Vk_To(vk::Result(res)));
        }

        SET_DEBUG_NAME_VK_OBJECT(device.GetDevice(), sampler_buffer.buffer, "SamplerDescriptorBuffer");

        return new DescriptorManagerBuffer(device, resource_buffer, sampler_buffer, manager_info);
    }

    DescriptorManagerBuffer::~DescriptorManagerBuffer() noexcept {
        m_device.GetDevice().destroy(c_resource_set_layout, m_device.GetAllocationCallbacks());
        m_device.GetDevice().destroy(c_sampler_set_layout, m_device.GetAllocationCallbacks());
        m_device.GetDevice().destroy(c_pipeline_layout, m_device.GetAllocationCallbacks());

        const auto sampler_count = m_device.GetSettings().sampler_count;
        for (const auto i : Counter(sampler_count)) {
            const auto sampler = c_samplers[i];
            if (sampler == VK_NULL_HANDLE) continue;
            m_device.GetDevice().destroy(sampler, m_device.GetAllocationCallbacks());
        }

        ::operator delete(c_samplers, sampler_count * sizeof(vk::Sampler), std::align_val_t{alignof(vk::Sampler)});
    }
    
    void DescriptorManagerBuffer::PushConstants(vk::CommandBuffer cmd_buffer, const void *data, u32 size, u32 offset) const noexcept {
        cmd_buffer.pushConstants(c_pipeline_layout, vk::ShaderStageFlagBits::eAll, offset, size, data);
    }

    void DescriptorManagerBuffer::BindCommandBuffer(vk::CommandBuffer cmd_buffer) const noexcept {
        const auto bind_info
            = std::array{
                vk::DescriptorBufferBindingInfoEXT{}
                .setUsage(vk::BufferUsageFlagBits::eSamplerDescriptorBufferEXT)
                .setAddress(c_sampler_buffer_address),
                vk::DescriptorBufferBindingInfoEXT{}
                .setUsage(vk::BufferUsageFlagBits::eResourceDescriptorBufferEXT)
                .setAddress(c_resource_buffer_address),
            };

        cmd_buffer.bindDescriptorBuffersEXT(bind_info);

        cmd_buffer.setDescriptorBufferOffsetsEXT(
            vk::PipelineBindPoint::eGraphics,
            c_pipeline_layout, 
            0, 
            {0, 1}, 
            {0, 0});

        cmd_buffer.setDescriptorBufferOffsetsEXT(
            vk::PipelineBindPoint::eCompute,
            c_pipeline_layout, 
            0, 
            {0, 1}, 
            {0, 0});

        cmd_buffer.setDescriptorBufferOffsetsEXT(
            vk::PipelineBindPoint::eRayTracingKHR,
            c_pipeline_layout, 
            0, 
            {0, 1}, 
            {0, 0});
    }

    void DescriptorManagerBuffer::WriteResourceDescriptor(u32 index, vk::DescriptorType type, vk::DescriptorDataEXT data) const noexcept {
        m_device.GetDevice().getDescriptorEXT(
                vk::DescriptorGetInfoEXT{}.setType(type).setData(data),
                c_resource_dst_size, 
                GetResourceHostPtr() + (index * c_resource_dst_size)
            );
    }

    vk::Result DescriptorManagerBuffer::WriteUniformBufferDescriptor(u32 index, const Buffer &buffer, BufferSubresource subresource) const noexcept {
        const auto descriptor_buffer_info
            = vk::DescriptorAddressInfoEXT{}
                .setAddress(buffer.GetDeviceAddress() + subresource.offset)
                .setRange(subresource.size ? subresource.size : buffer.GetDesc().size)
                ;

        WriteResourceDescriptor(index, vk::DescriptorType::eUniformBuffer, &descriptor_buffer_info);
        return vk::Result::eSuccess;
    }

    vk::Result DescriptorManagerBuffer::WriteSampledImageDescriptor(u32 index, const ImageView &image_view) const noexcept {
        const auto descriptor_image_info
            = vk::DescriptorImageInfo{}
                .setImageLayout(static_cast<const Vk::Image &>(*image_view.GetDesc().image).c_default_layout)
                .setImageView(image_view.GetImageView())
                ;

        WriteResourceDescriptor(index, vk::DescriptorType::eSampledImage, &descriptor_image_info);
        return vk::Result::eSuccess;
    }

    vk::Result DescriptorManagerBuffer::WriteStorageImageDescriptor(u32 index, const ImageView &image_view) const noexcept {
        const auto descriptor_image_info
            = vk::DescriptorImageInfo{}
                .setImageLayout(static_cast<const Vk::Image &>(*image_view.GetDesc().image).c_default_layout)
                .setImageView(image_view.GetImageView())
                ;

        WriteResourceDescriptor(index, vk::DescriptorType::eStorageImage, &descriptor_image_info);
        return vk::Result::eSuccess;
    }

    vk::Result DescriptorManagerBuffer::WriteSamplerDescriptor(u32 index, const SamplerDesc &sampler_desc) const noexcept {
        const auto sampler_or_result = m_device.GetDevice().createSampler(GetSamplerCreateInfo(sampler_desc), m_device.GetAllocationCallbacks());
        if (!sampler_or_result.has_value()) {
            m_device.Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to vkCreateSampler, vk::Result: {}", vk::to_string(sampler_or_result.result)));
            return sampler_or_result.result;
        }
        const auto sampler = sampler_or_result.value;

        {
            auto &sampler_in_vector = c_samplers[index];
    
            if (sampler_in_vector != VK_NULL_HANDLE) {
                m_device.GetDevice().destroy(sampler_in_vector, m_device.GetAllocationCallbacks());
            }
            
            sampler_in_vector = sampler;
        }

        m_device.GetDevice().getDescriptorEXT(
                vk::DescriptorGetInfoEXT{}.setType(vk::DescriptorType::eSampler).setData(&sampler),
                1, 
                GetSamplerHostPtr() + (index * c_sampler_dst_size)
            );
        return vk::Result::eSuccess;
    }

    ResultOr<DescriptorManagerHeap *> DescriptorManagerHeap::Create(Vk::Device &device) noexcept {
        DescriptorMemoryInfo resource_buffer{};
        DescriptorMemoryInfo sampler_buffer{};

        DescriptorHeapManagerInfo manager_info{};

        vk::PhysicalDeviceDescriptorHeapPropertiesEXT dst_heap_properties{};
        {
            vk::PhysicalDeviceProperties2 properties2{};
            properties2.pNext = &dst_heap_properties;
            device.GetPhysicalDevice().getProperties2(&properties2);
        }
        
        manager_info.resource_size = std::max(dst_heap_properties.imageDescriptorSize, dst_heap_properties.bufferDescriptorSize);
        manager_info.sampler_size = dst_heap_properties.samplerDescriptorSize;
        manager_info.resource = manager_info.resource_size * device.GetSettings().resource_count;
        manager_info.sampler = manager_info.sampler_size * device.GetSettings().sampler_count;
        manager_info.resource_heap_min_reserved_size = dst_heap_properties.minResourceHeapReservedRange;
        manager_info.sampler_heap_min_reserved_size = dst_heap_properties.minSamplerHeapReservedRange;

        auto buff_create_info 
            = vk::BufferCreateInfo{}
                .setSharingMode(vk::SharingMode::eExclusive)
                .setUsage(vk::BufferUsageFlagBits::eDescriptorHeapEXT | vk::BufferUsageFlagBits::eShaderDeviceAddress)
                .setSize(manager_info.resource + (manager_info.resource_heap_min_reserved_size));

        VkResult res;
        res = Utility::CreateBuffer(device, buff_create_info, dst_heap_properties.resourceHeapAlignment, resource_buffer);
        if (res != VK_SUCCESS) {
            device.Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to vmaCreateBufferWithAlignment for resource buffer, vk::Result: {}", vk::to_string(vk::Result(res))));
            return std::unexpected(Vk_To(vk::Result(res)));
        }

        SET_DEBUG_NAME_VK_OBJECT(device.GetDevice(), resource_buffer.buffer, "ResourceDescriptorHeap");

        buff_create_info.setSize(manager_info.sampler + manager_info.sampler_heap_min_reserved_size);

        res = Utility::CreateBuffer(device, buff_create_info, dst_heap_properties.samplerHeapAlignment, sampler_buffer);
        if (res != VK_SUCCESS) {
            device.Message(MessageSeverity::eError, MessageCategory::eGraphicsBackend, MessageID{0}, 
                std::format("Failed to vmaCreateBufferWithAlignment for sampler buffer, vk::Result: {}", vk::to_string(vk::Result(res))));
            return std::unexpected(Vk_To(vk::Result(res)));
        }
        SET_DEBUG_NAME_VK_OBJECT(device.GetDevice(), sampler_buffer.buffer, "SamplerDescriptorHeap");

        return new DescriptorManagerHeap(device, resource_buffer, sampler_buffer, manager_info);
    }

    vk::Result DescriptorManagerHeap::WriteUniformBufferDescriptor(u32 index, const Buffer &buffer, BufferSubresource subresource) const noexcept {
        const auto device_adress_range
            = vk::DeviceAddressRangeEXT{}
                .setAddress(buffer.GetDeviceAddress() + subresource.offset)
                .setSize(subresource.size ? subresource.size : buffer.GetDesc().size)
                ;

        const auto descriptor_info 
            = vk::ResourceDescriptorInfoEXT{}
                .setType(vk::DescriptorType::eUniformBuffer)
                .setData(&device_adress_range)
                ;

        return m_device.GetDevice().writeResourceDescriptorsEXT(
            descriptor_info, 
            {{
                GetResourceHostPtr() + (index * c_resource_dst_size), 
                c_resource_dst_size}});
    }

    vk::Result DescriptorManagerHeap::WriteSampledImageDescriptor(u32 index, const ImageView &image_view) const noexcept {
        const auto image_info
            = vk::ImageDescriptorInfoEXT{}
                .setLayout(static_cast<const Vk::Image &>(*image_view.GetDesc().image).c_default_layout)
                .setPView(&image_view.GetCreateInfo())
                ;

        const auto descriptor_info 
            = vk::ResourceDescriptorInfoEXT{}
                .setType(vk::DescriptorType::eSampledImage)
                .setData(&image_info)
                ;

        return m_device.GetDevice().writeResourceDescriptorsEXT(
            descriptor_info, 
            {{
                GetResourceHostPtr() + (index * c_resource_dst_size), 
                c_resource_dst_size}});
    }

    vk::Result DescriptorManagerHeap::WriteStorageImageDescriptor(u32 index, const ImageView &image_view) const noexcept {
        const auto image_info
            = vk::ImageDescriptorInfoEXT{}
                .setLayout(static_cast<const Vk::Image &>(*image_view.GetDesc().image).c_default_layout)
                .setPView(&image_view.GetCreateInfo())
                ;

        const auto descriptor_info 
            = vk::ResourceDescriptorInfoEXT{}
                .setType(vk::DescriptorType::eStorageImage)
                .setData(&image_info)
                ;

        return m_device.GetDevice().writeResourceDescriptorsEXT(
            descriptor_info, 
            {{
                GetResourceHostPtr() + (index * c_resource_dst_size), 
                c_resource_dst_size}});
    }

    vk::Result DescriptorManagerHeap::WriteSamplerDescriptor(u32 index, const SamplerDesc &sampler) const noexcept {
        const auto sampler_create_info = GetSamplerCreateInfo(sampler);

        return m_device.GetDevice().writeSamplerDescriptorsEXT(
            sampler_create_info, {{
                GetSamplerHostPtr() + (index * c_sampler_dst_size), 
                c_sampler_dst_size}});
    }

    void DescriptorManagerHeap::PushConstants(vk::CommandBuffer cmd_buffer, const void *data, u32 size, u32 offset) const noexcept {
        cmd_buffer.pushDataEXT(
            {offset, {data, size}}
        );
    }

    void DescriptorManagerHeap::BindCommandBuffer(vk::CommandBuffer cmd_buffer) const noexcept {
        cmd_buffer.bindResourceHeapEXT(
            vk::BindHeapInfoEXT{}
                .setHeapRange(vk::DeviceAddressRangeEXT{}
                    .setAddress(c_resource_buffer_address)
                    .setSize(c_resource_heap_size + c_resource_heap_min_reserved_size))
                .setReservedRangeOffset(c_resource_heap_size)
                .setReservedRangeSize(c_resource_heap_min_reserved_size)
            );

        cmd_buffer.bindSamplerHeapEXT(
            vk::BindHeapInfoEXT{}
                .setHeapRange(vk::DeviceAddressRangeEXT{}
                    .setAddress(c_sampler_buffer_address)
                    .setSize(c_sampler_heap_size + c_sampler_heap_min_reserved_size))
                .setReservedRangeOffset(c_sampler_heap_size)
                .setReservedRangeSize(c_sampler_heap_min_reserved_size)
            );
    }
}