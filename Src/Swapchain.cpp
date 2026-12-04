#include <DnmRHI/Swapchain/Swapchain.hpp>

namespace DnmRHI {
    SwapchainCapabilities Swapchain::GetCapabilities() const noexcept {
        //TODO: check somethings
        return IGetCapabilities();
    }

    Result Swapchain::Recreate(const SwapchainSettings &settings) noexcept {
        //TODO: check desc
        return IRecreate(settings);
    }
    
    ResultOr<u32> Swapchain::AcquireNextImage() noexcept {
        //TODO: check somethings
        return IAcquireNextImage();
    }
}