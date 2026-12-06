#pragma once

#include <DnmRHI/Types.hpp>

namespace DnmRHI {
    // std::span have some problems
    class Shader {
    public:
        static constexpr std::align_val_t c_ShaderAlignment = std::align_val_t{4u};

        explicit Shader(u8 *byte_code) noexcept
            : m_byte_code(byte_code) {}

        ~Shader() noexcept {
            if (m_byte_code)
                ::operator delete(m_byte_code, c_ShaderAlignment);
        }

        Shader(const Shader &) = delete;
        Shader &operator=(const Shader &) = delete;
        Shader(Shader &&o) noexcept {
            if (m_byte_code) delete m_byte_code;

            m_byte_code = o.m_byte_code;

            o.m_byte_code = nullptr;
        }
        Shader &operator=(Shader &&o) noexcept {
            if (this != &o) {
                if (m_byte_code) delete m_byte_code;

                m_byte_code = o.m_byte_code;

                o.m_byte_code = nullptr;
            }
            return *this;
        }

        const u8 *GetData() const noexcept { return m_byte_code; }
    private:
        u8 *m_byte_code{};

        friend class Device;
    };
}
