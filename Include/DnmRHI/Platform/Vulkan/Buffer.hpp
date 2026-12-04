#pragma once

#include <DnmRHI/Platform/Vulkan/Device.hpp>
#include <DnmRHI/Buffer/Buffer.hpp>

namespace DnmRHI::Vk {
    class Buffer final : public DnmRHI::Buffer {
    public:
        explicit Buffer(Vk::Device &device, const BufferDesc &desc, vk::Buffer buffer, VmaAllocation allocation, u8 *mapped_ptr, u64 device_address) 
            : DnmRHI::Buffer(device, desc, mapped_ptr, device_address), c_buffer(buffer), c_allocation(allocation) {}

        virtual ~Buffer() override {
            vmaDestroyBuffer(GetVkDevice.GetAllocator(), c_buffer, c_allocation);
        }

        [[nodiscard]] vk::Buffer GetBuffer() const noexcept { return c_buffer; }
        [[nodiscard]] VmaAllocation GetAllocation() const noexcept { return c_allocation; }
    private:
        const vk::Buffer c_buffer;
        const VmaAllocation c_allocation;
    };
}