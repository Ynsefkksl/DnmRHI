#pragma once

#include <DnmRHI/Common/ShaderStages.hpp>
#include <DnmRHI/Shader/Shader.hpp>
#include <span>
#include <string_view>

namespace DnmRHI {
    struct ShaderByteCodeHeader {
        alignas(4) u32 magic{};
        alignas(4) u32 shader_offset{};
        alignas(4) u32 shader_size{};
        alignas(4) ShaderStageFlagBit stage{};
        alignas(4) u32 entry_point_name_length{};
        c8 entry_point_name[];

        std::string_view GetShaderEntryPointName() const noexcept {
            return std::string_view(entry_point_name, entry_point_name_length);
        }
        std::span<const u8> GetShaderCode() const noexcept {
            return std::span<const u8>(reinterpret_cast<const u8 *>(this) + shader_offset, shader_size);
        }
    };

    inline ShaderByteCodeHeader *GetShaderCodeHeader(const Shader &shader) noexcept {
        return reinterpret_cast<ShaderByteCodeHeader *>(const_cast<u8 *>(shader.GetData()));
    }
}