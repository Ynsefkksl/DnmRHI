#pragma once

#include <DnmRHI/Types.hpp>

namespace DnmRHI {
    // std::span have some problems
    class Shader {
    public:
        explicit Shader(const u8 *byte_code, u64 byte_code_size) noexcept
            : m_byte_code(byte_code), m_byte_code_size(byte_code_size) {}

        ~Shader() noexcept {
            if (m_byte_code)
                ::operator delete(const_cast<u8 *>(m_byte_code), std::align_val_t{16});
        }

        Shader(const Shader &) = delete;
        Shader &operator=(const Shader &) = delete;
        Shader(Shader &&o) noexcept {
            if (m_byte_code) delete m_byte_code;

            m_byte_code = o.m_byte_code;
            m_byte_code_size = o.m_byte_code_size;

            o.m_byte_code = nullptr;
            o.m_byte_code_size = 0;
        }
        Shader &operator=(Shader &&o) noexcept {
            if (this != &o) {
                if (m_byte_code) delete m_byte_code;

                m_byte_code = o.m_byte_code;
                m_byte_code_size = o.m_byte_code_size;

                o.m_byte_code = nullptr;
                o.m_byte_code_size = 0;
            }
            return *this;
        }

        const u8 *GetData() const noexcept { return m_byte_code; }
        u64 GetByteCodeSize() const noexcept { return m_byte_code_size; }
    private:
        const u8 *m_byte_code{};
        u64 m_byte_code_size{};

        friend class Device;
    };
}
