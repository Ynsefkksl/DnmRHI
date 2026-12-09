#pragma once

#include <DnmRHI/Common/Subresource.hpp>
#include <DnmRHI/ImageView/ImageViewType.hpp>

namespace DnmRHI {
    struct ImageViewDesc {
        const Image *image;
        ImageSubresource subresource;
        ImageViewType type;

        constexpr auto &SetImage(const Image *image) noexcept { this->image = image; return *this; }
        constexpr auto &SetSubresource(ImageSubresource subresource) noexcept { this->subresource = subresource; return *this; }
        constexpr auto &SetType(ImageViewType type) noexcept { this->type = type; return *this; }
    };
}