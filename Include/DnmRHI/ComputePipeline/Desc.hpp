#pragma once

#include <DnmRHI/Types.hpp>
#include <DnmRHI/Shader/Shader.hpp>
#include <string>

namespace DnmRHI {
    struct ComputePipelineDesc { 
        std::string name;
        Shader *shader;
        
        constexpr auto &SetName(std::string_view name) noexcept { this->name = name; return *this; }
        constexpr auto &SetShaderByteCode(Shader *shader) noexcept { this->shader = shader; return *this; }
    };
}