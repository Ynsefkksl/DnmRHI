#pragma once

#include <DnmRHI/Types.hpp>
#include <DnmRHI/Utility/Flags.hpp>

namespace DnmRHI {
    enum class SampleCountFlagBit : u8 {
        e1 = 1 << 0,
        e2 = 1 << 1,
        e4 = 1 << 2,
        e8 = 1 << 3,
        e16 = 1 << 4,
    };
    using SampleCountFlags = Flags<SampleCountFlagBit>;
}

template <> struct DnmRHI::FlagTraits<DnmRHI::SampleCountFlagBit> {
    static constexpr b8 is_bitmask = true;
};