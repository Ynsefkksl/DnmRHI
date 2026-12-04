#pragma once

#include <DnmRHI/Buffer/Desc.hpp>

namespace DnmRHI {
    class Buffer : public Resource {
    protected:
        explicit Buffer(Device &device, const BufferDesc &desc, u8 *mapped_ptr, u64 device_address) noexcept 
            : c_desc(desc), Resource(device, ObjectType::eBuffer), c_mapped_ptr(mapped_ptr), c_buffer_device_address(device_address) {}
    public:
        template <typename T = void>
        [[nodiscard]] T *GetMappedPtr() const noexcept { return reinterpret_cast<T *>(c_mapped_ptr); }
        [[nodiscard]] u64 GetDeviceAddress() const noexcept { return c_buffer_device_address; }

        [[nodiscard]] const auto &GetDesc() const noexcept { return c_desc; }
    protected:
        const BufferDesc c_desc;

        u8 *const c_mapped_ptr{};
        const u64 c_buffer_device_address{};
    };
}