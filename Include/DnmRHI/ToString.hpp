#pragma once

#include <DnmRHI/DnmRHI.hpp>
#include <DnmRHI/Common/Format.hpp>
#include <DnmRHI/Common/FormatInfo.hpp>

namespace DnmRHI {
    constexpr std::string_view ToString(Result result) noexcept {
        switch (result) {
            case Result::eSuccess: return "Success";
            case Result::eOutOfSystemMemory: return "Out of System Memory";
            case Result::eOutOfDeviceMemory: return "Out of Device Memory";
            case Result::eDeviceLost: return "Device Lost";
            case Result::eTimeout: return "Timeout";
            case Result::eSwapchainOutOfDate: return "Swapchain Out of Date";
            case Result::eUnknown: return "Unknown";
            case Result::eCompileError: return "Compile Error";
            case Result::eUnsupportedFeature: return "Unsupported Feature";
            case Result::eInvalidParameter: return "Invalid Parameter";
            case Result::eInvalidUsage: return "Invalid Usage";
        }
    }

    constexpr std::string_view ToString(MessageSeverity severity) noexcept {
        switch (severity) {
            case MessageSeverity::eInfo: return "Info";
            case MessageSeverity::eWarning: return "Warning";
            case MessageSeverity::eError: return "Error";
        }
    }

    constexpr std::string_view ToString(MessageCategory severity) noexcept {
        switch (severity) {
            case MessageCategory::eGraphicsBackend: return "Graphics Backend";
            case MessageCategory::eRHI: return "RHI";
            case MessageCategory::eShaderCompiler: return "Shader Compiler";
            case MessageCategory::eUser: return "User";
        }
    }
    constexpr std::string_view ToString(HostMemoryAccess access) noexcept {
        switch (access) {
            case HostMemoryAccess::eWrite: return "Write";
            case HostMemoryAccess::eReadWrite: return "Read Write";
            case HostMemoryAccess::eNone: return "None";
        }
        return "TODO: HostMemoryAccess";
    }

    constexpr std::string_view ToString(MemoryType type) noexcept {
        switch (type) {
            case MemoryType::eAuto: return "Auto";
            case MemoryType::eDevice: return "Device";
            case MemoryType::eHost: return "Host";
        }
        return "TODO: MemoryType";
    }

    constexpr std::string_view ToString(CommandBufferType type) noexcept {
        switch (type) {
            case CommandBufferType::ePrimary: return "Primary";
            case CommandBufferType::eSecondary: return "Secondary";
        }
        return "TODO: CommandBufferType";
    }

    constexpr std::string_view ToString(CompareOp op) noexcept {
        switch (op) {
            case CompareOp::eNone: return "None";
            case CompareOp::eNever: return "Never";
            case CompareOp::eAlways: return "Always";
            case CompareOp::eEqual: return "Equal";
            case CompareOp::eNotEqual: return "Not Equal";
            case CompareOp::eLess: return "Less";
            case CompareOp::eLessOrEqual: return "Less Or Equal";
            case CompareOp::eGreater: return "Greater";
            case CompareOp::eGreaterOrEqual: return "Greater Or Equal";
        }
        return "TODO: CompareOp";
    }

    constexpr std::string_view ToString(FilterType filter) noexcept {
        switch (filter) {
            case FilterType::eNearest: return "Nearest";
            case FilterType::eLinear: return "Linear";
        }
        return "TODO: FilterType";
    }

    constexpr std::string_view ToString(Format format) noexcept {
        switch (format) {
            case Format::eUndefined: return "Undefined";
            case Format::eB8G8R8A8_Unorm: return "B8G8R8A8_Unorm";
            case Format::eB8G8R8A8_Srgb: return "B8G8R8A8_Srgb";
            case Format::eR8G8B8A8_Unorm: return "R8G8B8A8_Unorm";
            case Format::eR8G8B8A8_Snorm: return "R8G8B8A8_Snorm";
            case Format::eR8G8B8A8_Srgb: return "R8G8B8A8_Srgb";
            case Format::eR8G8B8A8_Int: return "R8G8B8A8_Int";
            case Format::eR8G8B8A8_Uint: return "R8G8B8A8_Uint";
            case Format::eR8G8_Unorm: return "R8G8_Unorm";
            case Format::eR8G8_Snorm: return "R8G8_Snorm";
            case Format::eR8G8_Int: return "R8G8_Int";
            case Format::eR8G8_Uint: return "R8G8_Uint";
            case Format::eR8_Unorm: return "R8_Unorm";
            case Format::eR8_Snorm: return "R8_Snorm";
            case Format::eR8_Int: return "R8_Int";
            case Format::eR8_Uint: return "R8_Uint";
            case Format::eR16G16B16A16_Unorm: return "R16G16B16A16_Unorm";
            case Format::eR16G16B16A16_Snorm: return "R16G16B16A16_Snorm";
            case Format::eR16G16B16A16_Int: return "R16G16B16A16_Int";
            case Format::eR16G16B16A16_Uint: return "R16G16B16A16_Uint";
            case Format::eR16G16B16A16_Float: return "R16G16B16A16_Float";
            case Format::eR16G16_Unorm: return "R16G16_Unorm";
            case Format::eR16G16_Snorm: return "R16G16_Snorm";
            case Format::eR16G16_Uint: return "R16G16_Uint";
            case Format::eR16G16_Int: return "R16G16_Int";
            case Format::eR16G16_Float: return "R16G16_Float";
            case Format::eR16_Uint: return "R16_Uint";
            case Format::eR16_Int: return "R16_Int";
            case Format::eR16_Float: return "R16_Float";
            case Format::eR16_Unorm: return "R16_Unorm";
            case Format::eR16_Snorm: return "R16_Snorm";
            case Format::eR32G32B32A32_Int: return "R32G32B32A32_Int";
            case Format::eR32G32B32A32_Uint: return "R32G32B32A32_Uint";
            case Format::eR32G32B32A32_Float: return "R32G32B32A32_Float";
            case Format::eR32G32_Int: return "R32G32_Int";
            case Format::eR32G32_Uint: return "R32G32_Uint";
            case Format::eR32G32_Float: return "R32G32_Float";
            case Format::eR32_Int: return "R32_Int";
            case Format::eR32_Uint: return "R32_Uint";
            case Format::eR32_Float: return "R32_Float";
            case Format::eR11G11B10_Ufloat: return "R11G11B10_Ufloat";
            case Format::eR10G10B10A2_Unorm: return "R10G10B10A2_Unorm";
            case Format::eR10G10B10A2_Uint: return "R10G10B10A2_Uint";
            case Format::eBC1_Rgba_Unorm: return "BC1_Rgba_Unorm";
            case Format::eBC1_Rgba_Srgb: return "BC1_Rgba_Srgb";
            case Format::eBC1_Rgb_Unorm: return "BC1_Rgb_Unorm";
            case Format::eBC1_Rgb_Srgb: return "BC1_Rgb_Srgb";
            case Format::eBC2_Unorm: return "BC2_Unorm";
            case Format::eBC2_Srgb: return "BC2_Srgb";
            case Format::eBC3_Unorm: return "BC3_Unorm";
            case Format::eBC3_Srgb: return "BC3_Srgb";
            case Format::eBC4_Unorm: return "BC4_Unorm";
            case Format::eBC4_Snorm: return "BC4_Snorm";
            case Format::eBC5_Unorm: return "BC5_Unorm";
            case Format::eBC5_Snorm: return "BC5_Snorm";
            case Format::eBC6H_Float: return "BC6H_Float";
            case Format::eBC6H_Ufloat: return "BC6H_Ufloat";
            case Format::eBC7_Unorm: return "BC7_Unorm";
            case Format::eBC7_Srgb: return "BC7_Srgb";
            case Format::eD32_Float: return "D32_Float";
            case Format::eD16_Unorm: return "D16_Unorm";
            case Format::eD16_Unorm_S8_Uint: return "D16_Unorm_S8_Uint";
            case Format::eD24_Unorm_S8_Uint: return "D24_Unorm_S8_Uint";
            case Format::eD32_Float_S8_Uint: return "D32_Float_S8_Uint";
        }
        return "TODO: Format";
    }

    constexpr std::string_view ToString(FormatDataType type) noexcept {
        switch (type) {
            case FormatDataType::eUndefined: return "Undefined";
            case FormatDataType::eFloat: return "Float";
            case FormatDataType::eUfloat: return "Ufloat";
            case FormatDataType::eInt: return "Int";
            case FormatDataType::eUint: return "Uint";
            case FormatDataType::eSnorm: return "Snorm";
            case FormatDataType::eUnorm: return "Unorm";
            case FormatDataType::eSrgb: return "Srgb";
        }
        return "TODO: FormatDataType";
    }

    constexpr std::string_view ToString(QueueType type) noexcept {
        switch (type) {
            case QueueType::eGeneral: return "General";
            case QueueType::eCompute: return "Compute";
            case QueueType::eCopy: return "Copy";
            case QueueType::Count: return "Count";
        }
        return "TODO: QueueType";
    }

    constexpr std::string_view ToString(PrimitiveTopology topology) noexcept {
        switch (topology) {
            case PrimitiveTopology::ePointList: return "Point List";
            case PrimitiveTopology::eLineList: return "Line List";
            case PrimitiveTopology::eLineStrip: return "Line Strip";
            case PrimitiveTopology::eTriangleList: return "Triangle List";
            case PrimitiveTopology::eTriangleStrip: return "Triangle Strip";
            case PrimitiveTopology::eTriangleFan: return "Triangle Fan";
        }
        return "TODO: PrimitiveTopology";
    }

    constexpr std::string_view ToString(PolygonMode mode) noexcept {
        switch (mode) {
            case PolygonMode::eFill: return "Fill";
            case PolygonMode::eLine: return "Line";
        }
        return "TODO: PolygonMode";
    }

    constexpr std::string_view ToString(CullMode mode) noexcept {
        switch (mode) {
            case CullMode::eNone: return "None";
            case CullMode::eFront: return "Front";
            case CullMode::eBack: return "Back";
        }
        return "TODO: CullMode";
    }

    constexpr std::string_view ToString(FrontFace face) noexcept {
        switch (face) {
            case FrontFace::eCounterClockwise: return "Counter Clockwise";
            case FrontFace::eClockwise: return "Clockwise";
        }
        return "TODO: FrontFace";
    }

    constexpr std::string_view ToString(StencilOp op) noexcept {
        switch (op) {
            case StencilOp::eKeep: return "Keep";
            case StencilOp::eZero: return "Zero";
            case StencilOp::eReplace: return "Replace";
            case StencilOp::eIncrementAndClamp: return "Increment And Clamp";
            case StencilOp::eDecrementAndClamp: return "Decrement And Clamp";
            case StencilOp::eInvert: return "Invert";
            case StencilOp::eIncrementAndWrap: return "Increment And Wrap";
            case StencilOp::eDecrementAndWrap: return "Decrement And Wrap";
        }
        return "TODO: StencilOp";
    }

    constexpr std::string_view ToString(BlendFactor factor) noexcept {
        switch (factor) {
            case BlendFactor::eZero: return "Zero";
            case BlendFactor::eOne: return "One";
            case BlendFactor::eSrcColor: return "Src Color";
            case BlendFactor::eOneMinusSrcColor: return "One Minus Src Color";
            case BlendFactor::eDstColor: return "Dst Color";
            case BlendFactor::eOneMinusDstColor: return "One Minus Dst Color";
            case BlendFactor::eSrcAlpha: return "Src Alpha";
            case BlendFactor::eOneMinusSrcAlpha: return "One Minus Src Alpha";
            case BlendFactor::eDstAlpha: return "Dst Alpha";
            case BlendFactor::eOneMinusDstAlpha: return "One Minus Dst Alpha";
            case BlendFactor::eConstantColor: return "Constant Color";
            case BlendFactor::eOneMinusConstantColor: return "One Minus Constant Color";
            case BlendFactor::eConstantAlpha: return "Constant Alpha";
            case BlendFactor::eOneMinusConstantAlpha: return "One Minus Constant Alpha";
            case BlendFactor::eSrcAlphaSaturate: return "Src Alpha Saturate";
        }
        return "TODO: BlendFactor";
    }

    constexpr std::string_view ToString(BlendOp op) noexcept {
        switch (op) {
            case BlendOp::eAdd: return "Add";
            case BlendOp::eSubtract: return "Subtract";
            case BlendOp::eReverseSubtract: return "Reverse Subtract";
            case BlendOp::eMinimum: return "Minimum";
            case BlendOp::eMaximum: return "Maximum";
        }
        return "TODO: BlendOp";
    }

    constexpr std::string_view ToString(ImageType type) noexcept {
        switch (type) {
            case ImageType::e2D: return "2D";
            case ImageType::e3D: return "3D";
        }
        return "TODO: ImageType";
    }

    constexpr std::string_view ToString(ImageViewType type) noexcept {
        switch (type) {
            case ImageViewType::e2D: return "2D";
            case ImageViewType::e2DArray: return "2D Array";
            case ImageViewType::e3D: return "3D";
            case ImageViewType::eCube: return "Cube";
            case ImageViewType::eCubeArray: return "Cube Array";
        }
        return "TODO: ImageViewType";
    }

    constexpr std::string_view ToString(SamplerAddressMode mode) noexcept {
        switch (mode) {
            case SamplerAddressMode::eRepeat: return "Repeat";
            case SamplerAddressMode::eMirroredRepeat: return "Mirrored Repeat";
            case SamplerAddressMode::eClampToEdge: return "Clamp To Edge";
            case SamplerAddressMode::eClampToBorder: return "Clamp To Border";
        }
        return "TODO: SamplerAddressMode";
    }

    constexpr std::string_view ToString(WindowPlatform platform) noexcept {
        switch (platform) {
            case WindowPlatform::eHeadless: return "Headless";
            case WindowPlatform::eWin32: return "Win32";
            case WindowPlatform::eWayland: return "Wayland";
            case WindowPlatform::eXcb: return "XCB";
            case WindowPlatform::eXLib: return "XLib";
        }
        return "TODO: WindowPlatform";
    }

    constexpr std::string ToString(BufferFlags flags) noexcept {
        std::string result;
        if (flags & BufferFlagBit::eUniform) result += "Uniform | ";
        if (flags & BufferFlagBit::eStorage) result += "Storage | ";
        if (flags & BufferFlagBit::eIndex) result += "Index | ";
        if (flags & BufferFlagBit::eIndirect) result += "Indirect | ";
        if (flags & BufferFlagBit::eConditional) result += "Conditional | ";
        if (flags & BufferFlagBit::eCopySrc) result += "Copy Src | ";
        if (flags & BufferFlagBit::eCopyDst) result += "Copy Dst | ";
        if (result.empty()) return "None";
        result.resize(result.size() - 3);
        return result;
    }

    constexpr std::string ToString(AspectFlags flags) noexcept {
        std::string result;
        if (flags & AspectFlagBit::eColor) result += "Color | ";
        if (flags & AspectFlagBit::eDepth) result += "Depth | ";
        if (flags & AspectFlagBit::eStencil) result += "Stencil | ";
        if (result.empty()) return "None";
        result.resize(result.size() - 3);
        return result;
    }

    constexpr std::string ToString(ColorComponentFlags flags) noexcept {
        std::string result;
        if (flags & ColorComponentFlagBit::eR) result += "R | ";
        if (flags & ColorComponentFlagBit::eG) result += "G | ";
        if (flags & ColorComponentFlagBit::eB) result += "B | ";
        if (flags & ColorComponentFlagBit::eA) result += "A | ";
        if (result.empty()) return "None";
        result.resize(result.size() - 3);
        return result;
    }

    constexpr std::string ToString(ResolveModeFlags flags) noexcept {
        std::string result;
        if (flags & ResolveModeFlagBit::eZero) result += "Zero | ";
        if (flags & ResolveModeFlagBit::eAverage) result += "Average | ";
        if (flags & ResolveModeFlagBit::eMin) result += "Min | ";
        if (flags & ResolveModeFlagBit::eMax) result += "Max | ";
        if (result.empty()) return "None";
        result.resize(result.size() - 3);
        return result;
    }

    constexpr std::string ToString(ShaderStageFlags flags) noexcept {
        std::string result;
        if (flags & ShaderStageFlagBit::eVertex) result += "Vertex | ";
        if (flags & ShaderStageFlagBit::eFragment) result += "Fragment | ";
        if (flags & ShaderStageFlagBit::eCompute) result += "Compute | ";
        if (flags & ShaderStageFlagBit::eMesh) result += "Mesh | ";
        if (flags & ShaderStageFlagBit::eTask) result += "Task | ";
        if (flags & ShaderStageFlagBit::eAnyHit) result += "Any Hit | ";
        if (flags & ShaderStageFlagBit::eCallable) result += "Callable | ";
        if (flags & ShaderStageFlagBit::eClosestHit) result += "Closest Hit | ";
        if (flags & ShaderStageFlagBit::eIntersection) result += "Intersection | ";
        if (flags & ShaderStageFlagBit::eMiss) result += "Miss | ";
        if (flags & ShaderStageFlagBit::eRaygen) result += "Raygen | ";
        if (result.empty()) return "None";
        result.resize(result.size() - 3);
        return result;
    }

    constexpr std::string ToString(ImageFlags flags) noexcept {
        std::string result;
        if (flags & ImageFlagBit::eSampled) result += "Sampled | ";
        if (flags & ImageFlagBit::eStorage) result += "Storage | ";
        if (flags & ImageFlagBit::eCopySrc) result += "Copy Src | ";
        if (flags & ImageFlagBit::eCopyDst) result += "Copy Dst | ";
        if (flags & ImageFlagBit::eAttachment) result += "Attachment | ";
        if (flags & ImageFlagBit::eVariableRateShadingAttachment) result += "Variable Rate Shading Attachment | ";
        if (flags & ImageFlagBit::eGeneralQueue) result += "General Queue | ";
        if (flags & ImageFlagBit::eComputeQueue) result += "Compute Queue | ";
        if (flags & ImageFlagBit::eCopyQueue) result += "Copy Queue | ";
        if (result.empty()) return "None";
        result.resize(result.size() - 3);
        return result;
    }

    constexpr std::string ToString(SampleCountFlags flags) noexcept {
        std::string result;
        if (flags & SampleCountFlagBit::e1) result += "1 | ";
        if (flags & SampleCountFlagBit::e2) result += "2 | ";
        if (flags & SampleCountFlagBit::e4) result += "4 | ";
        if (flags & SampleCountFlagBit::e8) result += "8 | ";
        if (flags & SampleCountFlagBit::e16) result += "16 | ";
        if (result.empty()) return "None";
        result.resize(result.size() - 3);
        return result;
    }

    constexpr std::string ToString(ColorSpaceFlags flags) noexcept {
        std::string result;
        if (flags & ColorSpaceFlagBit::eLinear) result += "Linear | ";
        if (flags & ColorSpaceFlagBit::eSrgb) result += "Srgb | ";
        if (result.empty()) return "None";
        result.resize(result.size() - 3);
        return result;
    }

    constexpr std::string ToString(VSyncFlags flags) noexcept {
        std::string result;
        if (flags & VSyncFlagBit::eImmediate) result += "Immediate | ";
        if (flags & VSyncFlagBit::eFifo) result += "Fifo | ";
        if (flags & VSyncFlagBit::eMailbox) result += "Mailbox | ";
        if (flags & VSyncFlagBit::eFifoRelaxed) result += "Fifo Relaxed | ";
        if (flags & VSyncFlagBit::eFifoLatestReady) result += "Fifo Latest Ready | ";
        if (result.empty()) return "None";
        result.resize(result.size() - 3);
        return result;
    }
}