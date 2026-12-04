#pragma once

#include <DnmRHI/ComputePipeline/Desc.hpp>

namespace DnmRHI {
    class ComputePipeline : public Object {
    protected:
        explicit ComputePipeline(Device &device, const ComputePipelineDesc &desc) noexcept : c_desc(desc), Object(device, ObjectType::eComputePipeline) {}
    public:
        [[nodiscard]] const auto &GetDesc() const noexcept { return c_desc; }
    protected:
        const ComputePipelineDesc c_desc;
    };
}