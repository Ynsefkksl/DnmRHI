#pragma once

#include <DnmRHI/Platform/Vulkan/Device.hpp>
#include <DnmRHI/ComputePipeline/ComputePipeline.hpp>

namespace DnmRHI::Vk {
    class ComputePipeline final : public DnmRHI::ComputePipeline {
    public:
        explicit ComputePipeline(Vk::Device &device, const ComputePipelineDesc &desc, vk::Pipeline pipeline) noexcept 
            : DnmRHI::ComputePipeline(device, desc), m_pipeline(pipeline) {}
        virtual ~ComputePipeline() override { 
            GetVkDevice.GetDevice().destroy(m_pipeline, GetVkDevice.GetAllocationCallbacks()); 
        }

        [[nodiscard]] auto GetPipeline() const noexcept { return m_pipeline; }
    private:
        const vk::Pipeline m_pipeline;
    };
};