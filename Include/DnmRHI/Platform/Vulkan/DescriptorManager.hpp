#pragma once

#include <DnmRHI/Platform/Vulkan/Device.hpp>
#include <DnmRHI/Platform/Vulkan/Buffer.hpp>

namespace DnmRHI::Vk {
    struct DescriptorMemoryInfo { 
        vk::Buffer buffer{};
        VmaAllocation allocation{};
        u8 *mapped_ptr{};
        u64 device_address{};
    };

    struct DescriptorBufferManagerInfo { 
        vk::Sampler *samplers{};
        vk::PipelineLayout pipeline_layout{};
        vk::DescriptorSetLayout resource_set_layout{};
        vk::DescriptorSetLayout sampler_set_layout{};
        u32 resource_descriptor_size{};
        u32 sampler_descriptor_size{};
    };

    struct DescriptorHeapManagerInfo { 
        u32 sampler{};
        u32 resource{};
        u32 sampler_size{};
        u32 resource_size{};
        u32 sampler_heap_min_reserved_size{};
        u32 resource_heap_min_reserved_size{};
    };

    class DescriptorManager {
    public:
        explicit DescriptorManager(Vk::Device &device, const DescriptorMemoryInfo &resource_buffer, const DescriptorMemoryInfo &sampler_buffer) noexcept 
            : m_device(device), c_resource_buffer(resource_buffer.buffer), c_sampler_buffer(sampler_buffer.buffer), c_resource_alloc(resource_buffer.allocation), c_sampler_alloc(sampler_buffer.allocation), 
            c_resource_mapped_ptr(resource_buffer.mapped_ptr), c_sampler_mapped_ptr(sampler_buffer.mapped_ptr), c_resource_buffer_address(resource_buffer.device_address), 
            c_sampler_buffer_address(sampler_buffer.device_address) {}
        virtual ~DescriptorManager() noexcept;
        
        virtual vk::Result WriteUniformBufferDescriptor(u32 index, const Buffer &buffer, BufferSubresource subresource) const noexcept = 0;
        virtual vk::Result WriteSampledImageDescriptor(u32 index, const ImageView &image) const noexcept = 0;
        virtual vk::Result WriteStorageImageDescriptor(u32 index, const ImageView &image) const noexcept = 0;
        virtual vk::Result WriteSamplerDescriptor(u32 index, const SamplerDesc &sampler) const noexcept = 0;

        [[nodiscard]] virtual vk::PipelineLayout GetPipelineLayout() const noexcept = 0;

        virtual void PushConstants(vk::CommandBuffer cmd_buffer, const void *data, u32 size, u32 offset) const noexcept = 0;
        virtual void BindCommandBuffer(vk::CommandBuffer cmd_buffer) const noexcept = 0;
    protected:
        static vk::SamplerCreateInfo GetSamplerCreateInfo(const SamplerDesc &sampler) noexcept;

        [[nodiscard]] u8 *GetResourceHostPtr() const noexcept { return c_resource_mapped_ptr; }
        [[nodiscard]] u8 *GetSamplerHostPtr() const noexcept { return c_sampler_mapped_ptr; }

        Vk::Device &m_device;
        const vk::Buffer c_resource_buffer{};
        const vk::Buffer c_sampler_buffer{};
        const VmaAllocation c_resource_alloc{};
        const VmaAllocation c_sampler_alloc{};
        u8 *const c_resource_mapped_ptr{};
        u8 *const c_sampler_mapped_ptr{};
        const u64 c_resource_buffer_address{};
        const u64 c_sampler_buffer_address{};
    };

    class DescriptorManagerBuffer final : public DescriptorManager {
        explicit DescriptorManagerBuffer(Vk::Device &device, const DescriptorMemoryInfo &resource_buffer, const DescriptorMemoryInfo &sampler_buffer, 
            const DescriptorBufferManagerInfo &info) noexcept
                : DescriptorManager(device, resource_buffer, sampler_buffer), c_samplers(info.samplers), c_pipeline_layout(info.pipeline_layout), c_resource_set_layout(info.resource_set_layout), 
            c_sampler_set_layout(info.sampler_set_layout), c_resource_dst_size(info.resource_descriptor_size), c_sampler_dst_size(info.sampler_descriptor_size) {}
    public:
        static ResultOr<DescriptorManagerBuffer *> Create(Vk::Device &device) noexcept;

        virtual ~DescriptorManagerBuffer() noexcept;

        virtual vk::Result WriteUniformBufferDescriptor(u32 index, const Buffer &buffer, BufferSubresource subresource) const noexcept override;
        virtual vk::Result WriteSampledImageDescriptor(u32 index, const ImageView &image) const noexcept override;
        virtual vk::Result WriteStorageImageDescriptor(u32 index, const ImageView &image) const noexcept override;
        virtual vk::Result WriteSamplerDescriptor(u32 index, const SamplerDesc &sampler) const noexcept override;

        [[nodiscard]] virtual vk::PipelineLayout GetPipelineLayout() const noexcept override { return c_pipeline_layout; }

        virtual void PushConstants(vk::CommandBuffer cmd_buffer, const void *data, u32 size, u32 offset) const noexcept override;
        virtual void BindCommandBuffer(vk::CommandBuffer cmd_buffer) const noexcept override;
    protected:
        void WriteResourceDescriptor(u32 index, vk::DescriptorType type, vk::DescriptorDataEXT data) const noexcept;

        vk::Sampler *const c_samplers{};
        const vk::PipelineLayout c_pipeline_layout{};

        const vk::DescriptorSetLayout c_resource_set_layout{};
        const vk::DescriptorSetLayout c_sampler_set_layout{};

        const u32 c_resource_dst_size{};
        const u32 c_sampler_dst_size{};
    };

    class DescriptorManagerHeap final : public DescriptorManager {
        explicit DescriptorManagerHeap(Vk::Device &device, const DescriptorMemoryInfo &resource_buffer, const DescriptorMemoryInfo &sampler_buffer, const DescriptorHeapManagerInfo &info) noexcept
            : DescriptorManager(device, resource_buffer, sampler_buffer), c_sampler_heap_size(info.sampler), c_resource_heap_size(info.resource), c_sampler_dst_size(info.sampler_size), 
            c_resource_dst_size(info.resource_size), c_sampler_heap_min_reserved_size(info.sampler_heap_min_reserved_size), c_resource_heap_min_reserved_size(info.resource_heap_min_reserved_size) {}
    public:
        static ResultOr<DescriptorManagerHeap *> Create(Vk::Device &device) noexcept;

        virtual ~DescriptorManagerHeap() noexcept = default;

        virtual vk::Result WriteUniformBufferDescriptor(u32 index, const Buffer &buffer, BufferSubresource subresource) const noexcept override;
        virtual vk::Result WriteSampledImageDescriptor(u32 index, const ImageView &image) const noexcept override;
        virtual vk::Result WriteStorageImageDescriptor(u32 index, const ImageView &image) const noexcept override;
        virtual vk::Result WriteSamplerDescriptor(u32 index, const SamplerDesc &sampler) const noexcept override;

        [[nodiscard]] virtual vk::PipelineLayout GetPipelineLayout() const noexcept override { return {}; }

        virtual void PushConstants(vk::CommandBuffer cmd_buffer, const void *data, u32 size, u32 offset) const noexcept override;
        virtual void BindCommandBuffer(vk::CommandBuffer cmd_buffer) const noexcept override;
    private:
        [[nodiscard]] u64 GetSamplerHeapReservedDeviceAddress() const noexcept { return c_sampler_buffer_address + c_sampler_heap_size; }
        [[nodiscard]] u64 GetResourceHeapReservedDeviceAddress() const noexcept { return c_resource_buffer_address + c_resource_heap_size; }

        const u32 c_resource_dst_size;
        const u32 c_sampler_dst_size;

        const u32 c_resource_heap_size;
        const u32 c_sampler_heap_size;

        const u32 c_resource_heap_min_reserved_size;
        const u32 c_sampler_heap_min_reserved_size;
    };
}