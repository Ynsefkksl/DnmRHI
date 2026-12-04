#pragma once

#include <DnmRHI/Image/Desc.hpp>

namespace DnmRHI {
    class Image : public Resource {
    protected:
        explicit Image(Device &device, const ImageDesc &desc) noexcept : c_desc(desc), Resource(device, ObjectType::eImage) {}
    public:
        [[nodiscard]] const auto &GetDesc() const noexcept { return c_desc; }
    protected:
        const ImageDesc c_desc;
    };
}