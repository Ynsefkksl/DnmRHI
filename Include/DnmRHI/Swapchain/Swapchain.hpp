#pragma once

#include <DnmRHI/Swapchain/Desc.hpp>
#include <span>
#include <vector>

namespace DnmRHI {
    class Swapchain : public Object {
    protected:
        explicit Swapchain(Device &device, const SwapchainDesc &desc) noexcept : c_desc(desc), Object(device, ObjectType::eSwapchain) {}
    public:
        SwapchainCapabilities GetCapabilities() const noexcept;
        Result Recreate(const SwapchainSettings &settings) noexcept;
        [[nodiscard]] ResultOr<u32> AcquireNextImage() noexcept;

        [[nodiscard]] auto GetImages() const noexcept { return std::span<const Image *const>(m_images); }
        [[nodiscard]] const auto &GetDesc() const noexcept { return c_desc; }
    protected:
        virtual SwapchainCapabilities IGetCapabilities() const noexcept = 0;
        virtual Result IRecreate(const SwapchainSettings &settings) noexcept = 0;
        [[nodiscard]] virtual ResultOr<u32> IAcquireNextImage() noexcept = 0;

        const SwapchainDesc c_desc;
        std::vector<Image *> m_images;
    };
}