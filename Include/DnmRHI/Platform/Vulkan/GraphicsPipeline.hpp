#pragma once

#include <DnmRHI/Platform/Vulkan/Device.hpp>
#include <DnmRHI/GraphicsPipeline/GraphicsPipeline.hpp>

namespace DnmRHI::Vk {
    class GraphicsPipeline final : public DnmRHI::GraphicsPipeline {
    public:
        explicit GraphicsPipeline(Vk::Device &device, const GraphicsPipelineDesc &desc, vk::Pipeline pipeline) noexcept
            : DnmRHI::GraphicsPipeline(device, desc) , c_pipeline(pipeline) {}
        virtual ~GraphicsPipeline() override { 
            GetVkDevice.GetDevice().destroy(c_pipeline, GetVkDevice.GetAllocationCallbacks()); 
        }

        [[nodiscard]] auto GetPipeline() const noexcept { return c_pipeline; }
    private:
        const vk::Pipeline c_pipeline;
    };
};