#pragma once

#include <DnmRHI/Platform/Vulkan/Device.hpp>
#include <DnmRHI/ImageView/ImageView.hpp>

namespace DnmRHI::Vk {
    class ImageView final : public DnmRHI::ImageView {
    public:
        explicit ImageView(Vk::Device &device, const DnmRHI::ImageViewDesc &desc, vk::ImageViewCreateInfo create_info, vk::ImageView image_view) noexcept 
            : DnmRHI::ImageView(device, desc), c_create_info(create_info), c_image_view(image_view) {}
            
        virtual ~ImageView() noexcept override {
            if (c_image_view) GetVkDevice.GetDevice().destroy(c_image_view);
        }

        [[nodiscard]] auto GetImageView() const noexcept { return c_image_view; }
        [[nodiscard]] const auto &GetCreateInfo() const noexcept { return c_create_info; }
    private:
        const vk::ImageViewCreateInfo c_create_info;
        const vk::ImageView c_image_view;
    };
}