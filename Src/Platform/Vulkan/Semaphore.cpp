#include <DnmRHI/Platform/Vulkan/Semaphore.hpp>

namespace DnmRHI::Vk {
    ResultOr<u64> Semaphore::IGetValue() noexcept {
        return GetVkDevice.GetDevice().getSemaphoreCounterValue(c_semaphore).value;
    }

    Result Semaphore::ISignal(u64 value) noexcept {
        [[maybe_unused]] auto _ = GetVkDevice.GetDevice().signalSemaphore({c_semaphore, value});
        return Result::eSuccess;
    }
};