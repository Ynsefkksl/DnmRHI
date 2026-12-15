#include <DnmRHI/Common/FormatInfo.hpp>
#include <DnmRHI/Device/Device.hpp>
#include <DnmRHI/Device/D3D12Settings.hpp>
#include <DnmRHI/Device/VulkanSettings.hpp>
#include <DnmRHI/Shader/Desc.hpp>
#include <DnmRHI/Buffer/Buffer.hpp>
#include <DnmRHI/Image/Image.hpp>
#include <DnmRHI/CommandBuffer/CommandBuffer.hpp>
#include <DnmRHI/GraphicsPipeline/GraphicsPipeline.hpp>
#include <DnmRHI/ComputePipeline/ComputePipeline.hpp>
#include <DnmRHI/Semaphore/Semaphore.hpp>
#include <DnmRHI/Swapchain/Swapchain.hpp>
#include <DnmRHI/ImageView/ImageView.hpp>
#include <DnmRHI/Utility/Counter.hpp>
#include <DnmRHI/Shader/ByteCodeHeader.hpp>
#include <DnmRHI/DnmRHIShaderModuleSource.hpp>
#if defined(DnmRHI_Backend_Vulkan)
    #include <spirv-tools/libspirv.hpp>
#endif
#include <format>

#include <slang/slang.h>
#include <slang/slang-com-helper.h>
#include <slang/slang-com-ptr.h>

namespace DnmRHI {
    #if !defined(DnmRHI_Backend_D3D12)
        [[nodiscard]] std::vector<DeviceInfo> QuerySupportedD3D12Devices() noexcept {
            return {};
        }

        [[nodiscard]] ResultOr<Device *> CreateD3D12Device(const DeviceInfo &device_info, DeviceSettings device_settings, const D3D12Settings &d3d12_settings) noexcept {
            return std::unexpected(Result::eInvalidParameter);
        }
    #endif

    #if !defined(DnmRHI_Backend_Vulkan)
        [[nodiscard]] std::vector<DeviceInfo> QuerySupportedVulkanDevices() noexcept {
            return {};
        }

        [[nodiscard]] ResultOr<Device *> CreateVulkanDevice(const DeviceInfo &device_info, DeviceSettings device_settings, const VulkanSettings &vk_settings) noexcept {
            return std::unexpected(Result::eInvalidParameter);
        }
    #endif

    static constexpr ShaderStageFlagBit ToSlangShaderStageFlagBits(SlangStage stage) noexcept {
        switch (stage) {
            case SLANG_STAGE_VERTEX:        return ShaderStageFlagBit::eVertex;
            case SLANG_STAGE_FRAGMENT:      return ShaderStageFlagBit::eFragment;
            case SLANG_STAGE_COMPUTE:       return ShaderStageFlagBit::eCompute;
            case SLANG_STAGE_MESH:          return ShaderStageFlagBit::eMesh;
            case SLANG_STAGE_AMPLIFICATION: return ShaderStageFlagBit::eTask;
            case SLANG_STAGE_ANY_HIT:       return ShaderStageFlagBit::eAnyHit;
            case SLANG_STAGE_CALLABLE:      return ShaderStageFlagBit::eCallable;
            case SLANG_STAGE_CLOSEST_HIT:   return ShaderStageFlagBit::eClosestHit;
            case SLANG_STAGE_INTERSECTION:  return ShaderStageFlagBit::eIntersection;
            case SLANG_STAGE_MISS:          return ShaderStageFlagBit::eMiss;
            case SLANG_STAGE_RAY_GENERATION:return ShaderStageFlagBit::eRaygen;
            default:                        return ShaderStageFlagBit{};
        }
    }

    // TODO: maybe these have own file
    static constexpr b8 CheckDesc(Device &device, const BufferDesc &desc) noexcept {
        b8 is_valid = true;
        
        if (desc.size == 0) {
            is_valid = false;
        }
        if (desc.flags.None()) {
            is_valid = false;
        }
        // min align must 256 bytes for uniform buffer, d3d12 requirement
        if (desc.flags.Has(BufferFlagBit::eUniform) && (desc.align >> 8) == 0) {
            is_valid = false;
        }
        // min align must 64 bytes for storage buffer
        if (desc.flags.Has(BufferFlagBit::eStorage) && (desc.align >> 5) == 0) {
            is_valid = false;
        }

        return is_valid;
    }

    static constexpr b8 CheckDesc(Device &device, const ImageDesc &desc) noexcept {
        b8 is_valid = true;
        
        if (desc.extent.width == 0 || desc.extent.height == 0 || desc.extent.depth == 0) {
            is_valid = false;
        }
        if (desc.flags.None()) {
            is_valid = false;
        }
        if (desc.format == Format::eUndefined) {
            is_valid = false;
        }
        if (desc.mipmap_count == 0) {
            is_valid = false;
        }
        if (desc.type == ImageType::e3D && desc.flags.Has(ImageFlagBit::eStorage)) {
            is_valid = false;
        }
        if (
            desc.flags.Has(DnmRHI::ImageFlagBit::eGeneralQueue)
            | desc.flags.Has(DnmRHI::ImageFlagBit::eComputeQueue)
            | desc.flags.Has(DnmRHI::ImageFlagBit::eCopyQueue)
        ) {
            const b8 has_general_queue = desc.flags.Has(DnmRHI::ImageFlagBit::eGeneralQueue);
            const b8 has_compute_queue = desc.flags.Has(DnmRHI::ImageFlagBit::eComputeQueue);
            const b8 has_copy_queue = desc.flags.Has(DnmRHI::ImageFlagBit::eCopyQueue);

            if (!has_general_queue) {
                if (desc.flags.Has(ImageFlagBit::eAttachment) || desc.flags.Has(ImageFlagBit::eVariableRateShadingAttachment)) {
                    is_valid = false;
                }
            }

            if (!has_general_queue && !has_compute_queue) {
                if (desc.flags.Has(ImageFlagBit::eStorage) | desc.flags.Has(ImageFlagBit::eSampled)) {
                    is_valid = false;
                }
            }
        }

        return is_valid;
    }

    static constexpr b8 CheckDesc(Device &device, const ComputePipelineDesc &desc) noexcept {
        b8 is_valid = true;

        if (desc.shader == nullptr) {
            is_valid = false;
        }

        const auto *shader_header = DnmRHI::GetShaderCodeHeader(*desc.shader);
        if (shader_header->magic != device.ShaderHeaderMagic()) {
            is_valid = false;
        }

        if (shader_header->entry_point_name_length == 0) {
            is_valid = false;
        }
        
        return is_valid;
    }

    static constexpr b8 CheckDesc(Device &device, const GraphicsPipelineDesc &desc) noexcept {
        b8 is_valid = true;
        
        for (const auto &color_output_state : desc.color_output_state.color_attachment_formats) {
            if (color_output_state.format == Format::eUndefined) {
                is_valid = false;
                break;
            }
        }

        {
            if (desc.rasterization_state.viewport_count == 0) {
                is_valid = false;
            }

            if (desc.rasterization_state.scissor_count == 0) {
                is_valid = false;
            }
        }

        {
            ShaderStageFlags stages;

            for (const auto *shader : desc.shaders) {
                if (shader == nullptr) {
                    is_valid = false;
                    break;
                }

                const auto *shader_header = DnmRHI::GetShaderCodeHeader(*shader);
                if (shader_header->magic != device.ShaderHeaderMagic()) {
                    is_valid = false;
                    break;
                }

                if (shader_header->entry_point_name_length == 0) {
                    is_valid = false;
                    break;
                }

                if (stages.Has(shader_header->stage)) {
                    is_valid = false;
                    break;
                }

                stages |= shader_header->stage;
            }

            if (!(stages.Has(ShaderStageFlagBit::eVertex | ShaderStageFlagBit::eFragment)
                | stages.Has(ShaderStageFlagBit::eTask | ShaderStageFlagBit::eMesh | ShaderStageFlagBit::eFragment)
                | stages.Has(ShaderStageFlagBit::eMesh | ShaderStageFlagBit::eFragment)
            )) {
                is_valid = false;
            }
        }

        return is_valid;
    }

    static constexpr b8 CheckDesc(Device &device, const CommandBufferDesc &desc) noexcept {
        b8 is_valid = true;
        
        if (desc.queue_type == QueueType::Count) {
            is_valid = false;
        }

        return is_valid;
    }

    static constexpr b8 CheckDesc(Device &device, const SemaphoreDesc &desc) noexcept {
        b8 is_valid = true;
        return is_valid;
    }

    // TODO: check swapchain desc
    static constexpr b8 CheckDesc(Device &device, const SwapchainDesc &desc) noexcept {
        b8 is_valid = true;
        return is_valid;
    }

    static constexpr b8 CheckDesc(Device &device, const ShaderDesc &desc) noexcept {
        b8 is_valid = true;
        
        if (desc.byte_code.empty()) {
            is_valid = false;
        }

        if (desc.entry_point.empty()) {
            is_valid = false;
        }

        if (desc.module_name.empty()) {
            is_valid = false;
        }

        return is_valid;
    }

    static constexpr b8 CheckBufferSubresource(Device &device, const Buffer &buffer, BufferSubresource &subres) noexcept {
        b8 is_valid = true;

        if (subres.offset + subres.size > buffer.GetDesc().size) {
            is_valid = false;
        }

        if (subres.size > buffer.GetDesc().size) {
            subres.size = buffer.GetDesc().size;
        }

        return is_valid;
    }

    static constexpr b8 CheckImageSubresource(Device &device, const Image &image, ImageSubresource &subres) noexcept {
        b8 is_valid = true;
        
        {
            if (subres.base_mipmap + subres.mipmap_count > image.GetDesc().mipmap_count) {
                is_valid = false;
            }
    
            if (subres.mipmap_count > image.GetDesc().mipmap_count) {
                subres.mipmap_count = image.GetDesc().mipmap_count;
            }
        }

        if (image.GetDesc().type == ImageType::e2D) {
            if (subres.base_layer + subres.layer_count > image.GetDesc().extent.depth) {
                is_valid = false;
            }
    
            if (subres.layer_count > image.GetDesc().extent.depth) {
                subres.layer_count = image.GetDesc().extent.depth;
            }
        }
        else {
            if (!(subres.base_layer == 0 && subres.layer_count == 1)) {
                is_valid = false;
            }
        }

        if (subres.aspect_flags.None()) {
            if (IsDepthStencilFormat(image.GetDesc().format)) {
                subres.aspect_flags = AspectFlagBit::eDepth | AspectFlagBit::eStencil;
            }
            else if (IsDepthFormat(image.GetDesc().format)) {
                subres.aspect_flags = AspectFlagBit::eDepth;
            }
            else {
                subres.aspect_flags = AspectFlagBit::eColor;
            }
        }

        return is_valid;
    }

    static constexpr b8 CheckDesc(Device &device, ImageViewDesc &desc) noexcept {
        b8 is_valid = true;

        if (desc.image == nullptr) {
            is_valid = false;
        }

        if (!CheckImageSubresource(device, *desc.image, desc.subresource)) {
            is_valid = false;
        }

        // TODO: check image view type

        return is_valid;
    }

    ResultOr<Device *> CreateDevice(const DeviceInfo &device_info, DeviceSettings device_settings) noexcept {
        switch (device_info.api) {
            case GraphicsApi::eVulkan: return CreateVulkanDevice(device_info, device_settings, {});
            case GraphicsApi::eD3D12: return CreateD3D12Device(device_info, device_settings, {});
        }
        std::unreachable();
    }

    Device::~Device() {
        if (m_compiler_session) {
            m_compiler_session->release();
            m_compiler_session = nullptr;
        }
        if (m_compiler_global_session) {
            m_compiler_global_session->release();
            m_compiler_global_session = nullptr;
        }
    }

    Result Device::Init() noexcept {
        if (GetSettings().rhi_validation) {
            // is already initialized
            if (m_compiler_session)
                return Result::eInvalidUsage;
        }

        auto result = IInit();

        if (result == Result::eSuccess) {
            Slang::ComPtr<slang::IBlob> diagnostics_blob;

            Slang::ComPtr<slang::IModule> slang_module; 
            slang_module = m_compiler_session->loadModuleFromSourceString(
                "DnmRHI",
                nullptr,
                c_Dnm_RHI_Shader_Module.data(),
                diagnostics_blob.writeRef()
            );

            if (diagnostics_blob) {
                Message(MessageSeverity::eError, MessageCategory::eRHI, MessageID(~0), "DnmRHI.slang is broken plase create a issue");
                return Result::eCompileError;
            }
        }

        return result; 
    }

    Result Device::WaitIdle() noexcept {
        return IWaitIdle();
    }

    ResultOr<Buffer *> Device::CreateBuffer(const BufferDesc &desc) noexcept {
        if (GetSettings().rhi_validation) {
            if (!CheckDesc(*this, desc))
                return std::unexpected(Result::eInvalidParameter);
        }

        return ICreateBuffer(desc);
    }

    ResultOr<Image *> Device::CreateImage(const ImageDesc &desc) noexcept {
        if (GetSettings().rhi_validation) {
            if (!CheckDesc(*this, desc))
                return std::unexpected(Result::eInvalidParameter);
        }

        return ICreateImage(desc);
    }

    ResultOr<CommandBuffer *> Device::CreateCommandBuffer(const CommandBufferDesc &desc) noexcept {
        if (GetSettings().rhi_validation) {
            if (!CheckDesc(*this, desc))
                return std::unexpected(Result::eInvalidParameter);
        }
        return ICreateCommandBuffer(desc);
    }

    ResultOr<GraphicsPipeline *> Device::CreateGraphicsPipeline(const GraphicsPipelineDesc &desc) noexcept {
        if (!CheckDesc(*this, desc))
            return std::unexpected(Result::eInvalidParameter);

        return ICreateGraphicsPipeline(desc);
    }

    ResultOr<ComputePipeline *> Device::CreateComputePipeline(const ComputePipelineDesc &desc) noexcept {
        if (!CheckDesc(*this, desc))
            return std::unexpected(Result::eInvalidParameter);

        return ICreateComputePipeline(desc);
    }

    ResultOr<Semaphore *> Device::CreateSemaphore(const SemaphoreDesc &desc) noexcept {
        if (GetSettings().rhi_validation) {
            if (!CheckDesc(*this, desc))
                return std::unexpected(Result::eInvalidParameter);
        }
        return ICreateSemaphore(desc);
    }

    ResultOr<Swapchain *> Device::CreateSwapchain(const SwapchainDesc &desc) noexcept {
        if (GetSettings().rhi_validation) {
            if (!CheckDesc(*this, desc))
                return std::unexpected(Result::eInvalidParameter);
        }
        return ICreateSwapchain(desc);
    }

    ResultOr<ImageView *> Device::CreateImageView(const ImageViewDesc &desc) noexcept {
        ImageViewDesc desc_copy{desc};
        if (GetSettings().rhi_validation) {
            if (!CheckDesc(*this, desc_copy))
                return std::unexpected(Result::eInvalidParameter);
        }
        return ICreateImageView(desc_copy);
    }

    ResultOr<Shader> Device::CompileShader(const ShaderDesc &desc) noexcept {
        Slang::ComPtr<slang::IModule> slang_module;

        {
            for (const auto i : Counter(m_compiler_session->getLoadedModuleCount())) {
                auto *module_ = m_compiler_session->getLoadedModule(i);
                if (std::string(module_->getName()) == desc.module_name) {
                    slang_module = module_; 
                }
            }

            if (!slang_module) {
                auto *blob = slang_createBlob(desc.byte_code.data(), desc.byte_code.size());
    
                Slang::ComPtr<slang::IBlob> diagnostics_blob;
                slang_module = m_compiler_session->loadModuleFromSource(
                    desc.module_name.data(), 
                    nullptr, 
                    blob, 
                    diagnostics_blob.writeRef());
                if (diagnostics_blob) {
                    // TODO: fix massage ids
                    Message(!slang_module ? MessageSeverity::eError : MessageSeverity::eWarning, MessageCategory::eShaderCompiler, 
                        MessageID{0}, std::string_view{static_cast<const char *>(diagnostics_blob->getBufferPointer()), diagnostics_blob->getBufferSize()});
                    if (!slang_module) {
                        return std::unexpected(Result::eCompileError);
                    }
                }
            }
        }
        Slang::ComPtr<slang::IEntryPoint> entry_point;
        slang_module->findEntryPointByName(desc.entry_point.data(), entry_point.writeRef());

        if (!entry_point) {
            Message(MessageSeverity::eError, MessageCategory::eShaderCompiler, 
                MessageID{0}, std::format("entry point not found; entry point: {}", desc.entry_point));
            return std::unexpected(Result::eCompileError);
        }

        slang::IComponentType *component_types[] = {
            slang_module,
            entry_point
        };

        Slang::ComPtr<slang::IComponentType> composed_program;
        {
            Slang::ComPtr<slang::IBlob> diagnostics_blob;
            
            m_compiler_session->createCompositeComponentType(
                component_types,
                2,
                composed_program.writeRef(),
                diagnostics_blob.writeRef());

            if (diagnostics_blob) {
                // TODO: fix massage ids
                Message(!composed_program ? MessageSeverity::eError : MessageSeverity::eWarning, MessageCategory::eShaderCompiler, 
                    MessageID{0}, std::string_view{static_cast<const char *>(diagnostics_blob->getBufferPointer()), diagnostics_blob->getBufferSize()});
                if (!composed_program) {
                    return std::unexpected(Result::eCompileError);
                }
            }
        }

        Slang::ComPtr<slang::IComponentType> linked_program;
        {
            Slang::ComPtr<slang::IBlob> diagnostics_blob;
            SlangResult result = composed_program->link(
                linked_program.writeRef(),
                diagnostics_blob.writeRef());

            if (diagnostics_blob) {
                // TODO: fix massage ids
                Message(!linked_program ? MessageSeverity::eError : MessageSeverity::eWarning, MessageCategory::eShaderCompiler, 
                    MessageID{0}, std::string_view{static_cast<const char *>(diagnostics_blob->getBufferPointer()), diagnostics_blob->getBufferSize()});
                if (!linked_program) {
                    return std::unexpected(Result::eCompileError);
                }
            }
        }

        auto *entry_point_refl = linked_program->getLayout()->findEntryPointByName(desc.entry_point.data());
        // for mangling
        u32 entry_point_name_size = strlen(entry_point_refl->getName());

        Slang::ComPtr<slang::IBlob> code_blob;
        {
            Slang::ComPtr<slang::IBlob> diagnostics_blob;

            linked_program->getEntryPointCode(0, 0, code_blob.writeRef(), diagnostics_blob.writeRef());
            if (diagnostics_blob) {
                // TODO: fix massage ids
                Message(!code_blob ? MessageSeverity::eError : MessageSeverity::eWarning, MessageCategory::eShaderCompiler, 
                    MessageID{0}, std::string_view{static_cast<const c8 *>(diagnostics_blob->getBufferPointer()), diagnostics_blob->getBufferSize()});
                if (!code_blob) {
                    return std::unexpected(Result::eCompileError);
                }
            }
        }

        
        if (m_device_info.api == GraphicsApi::eVulkan) {
            const auto strip_unused_caps = [] (const u32 *in_data, u32 in_size_bytes,
                                            u8 *out_data, u32 &out_size_bytes,
                                            std::span<const u32> caps_to_remove) -> bool {
                constexpr usize header_words = 5;
                constexpr u32 op_extension  = 10;
                constexpr u32 op_capability = 17;
                constexpr u32 magic = 0x07230203;

                out_size_bytes = 0;

                if (!in_data || !out_data || (in_size_bytes % sizeof(u32)) != 0)
                    return false;

                const usize word_count = in_size_bytes / sizeof(u32);
                if (word_count < header_words || in_data[0] != magic)
                    return false;

                std::memcpy(out_data, in_data, header_words * sizeof(u32));
                usize out_words = header_words;
                usize i = header_words;

                while (i < word_count) {
                    const u32 opcode = in_data[i] & 0xFFFF;
                    const u32 count  = in_data[i] >> 16;

                    if (count == 0 || count > word_count - i)
                        return false;                       // bozuk modül

                    if (opcode != op_capability && opcode != op_extension)
                        break;

                    const bool remove =
                        opcode == op_capability && count >= 2 &&
                        std::find(caps_to_remove.begin(), caps_to_remove.end(), in_data[i + 1]) != caps_to_remove.end();

                    if (!remove) {
                        std::memcpy(out_data + out_words * sizeof(u32), in_data + i, count * sizeof(u32));
                        out_words += count;
                    }
                    i += count;
                }

                if (i < word_count) {
                    std::memcpy(out_data + out_words * sizeof(u32), in_data + i, (word_count - i) * sizeof(u32));
                    out_words += word_count - i;
                }

                out_size_bytes = static_cast<u32>(out_words * sizeof(u32));
                return true;
            };
            const auto header_size = sizeof(ShaderByteCodeHeader) + entry_point_name_size + 1 /* for null terminator*/;

            // align to Shader::c_ShaderAlignment
            const auto shader_offset = (header_size + (static_cast<u32>(Shader::c_ShaderAlignment) - 1)) & ~(static_cast<u32>(Shader::c_ShaderAlignment) - 1);

            auto *shader_byte_code = static_cast<u8 *>(::operator new(
                code_blob->getBufferSize() + shader_offset, 
                Shader::c_ShaderAlignment, 
                std::nothrow));

            u32 shader_size{};

            static constexpr auto caps_to_remove = std::array{
                4435u, //spv::CapabilityStoragePushConstant16
                4450u, //spv::CapabilityStoragePushConstant8
            };

            // slang puts unnecessary capabilities in the spirv code, some device don't support them, so we remove them here
            strip_unused_caps(static_cast<const u32 *>(code_blob->getBufferPointer()), static_cast<u32>(code_blob->getBufferSize()), 
                shader_byte_code + shader_offset, shader_size, caps_to_remove);

            if (GetSettings().shader_debug) {
                spvtools::SpirvTools tools(SPV_ENV_VULKAN_1_4);
                    
                tools.SetMessageConsumer([this](spv_message_level_t level, const char* source,
                                            const spv_position_t& position, const char* message) {
                    Message(level == SPV_MSG_FATAL || level == SPV_MSG_INTERNAL_ERROR || level == SPV_MSG_ERROR ? MessageSeverity::eError : MessageSeverity::eWarning, 
                        MessageCategory::eShaderCompiler, MessageID(~0), std::format("[SPIR-V]  {}: {}", position.index, message));
                });

                spvtools::ValidatorOptions options;
                options.SetScalarBlockLayout(true);

                const auto result = tools.Validate(
                    reinterpret_cast<const u32 *>(shader_byte_code + shader_offset), 
                    shader_size / sizeof(u32), options);

                if (!result) {
                    Message(MessageSeverity::eError, MessageCategory::eShaderCompiler, 
                        MessageID(~0), "SPIR-V validation failed");
                    return std::unexpected(Result::eCompileError);
                }
            }
            
            Shader shader(shader_byte_code);

            auto *shader_header = reinterpret_cast<ShaderByteCodeHeader *>(shader_byte_code);
            shader_header->magic = ShaderHeaderMagic();
            shader_header->shader_offset = shader_offset;
            shader_header->shader_size = shader_size;
            shader_header->stage = ToSlangShaderStageFlagBits(entry_point_refl->getStage());
            shader_header->entry_point_name_length = entry_point_name_size;

            std::memcpy(shader_header->entry_point_name, entry_point_refl->getName(), entry_point_name_size + 1);
            return shader;
        }
        else {
            const auto header_size = sizeof(ShaderByteCodeHeader) + entry_point_name_size + 1 /* for null terminator*/;

            // align to Shader::c_ShaderAlignment
            const auto shader_offset = (header_size + (static_cast<u32>(Shader::c_ShaderAlignment) - 1)) & ~(static_cast<u32>(Shader::c_ShaderAlignment) - 1);

            auto *shader_byte_code = static_cast<u8 *>(::operator new(
                code_blob->getBufferSize() + shader_offset, 
                Shader::c_ShaderAlignment, 
                std::nothrow));
    
            Shader shader(shader_byte_code);
    
            auto *shader_header = reinterpret_cast<ShaderByteCodeHeader *>(shader_byte_code);
            shader_header->magic = ShaderHeaderMagic();
            shader_header->shader_size = code_blob->getBufferSize();
            shader_header->stage = ToSlangShaderStageFlagBits(entry_point_refl->getStage());
            shader_header->entry_point_name_length = entry_point_name_size;
            shader_header->shader_offset = shader_offset;
    
            std::memcpy(shader_header->entry_point_name, entry_point_refl->getName(), entry_point_name_size + 1);
            std::memcpy(shader_byte_code + shader_offset, code_blob->getBufferPointer(), code_blob->getBufferSize());

            return shader;
        }
    }

    Result Device::AddModule(const ModuleDesc &desc) noexcept {
        Slang::ComPtr<slang::IModule> slang_module;

        {
            for (const auto i : Counter(m_compiler_session->getLoadedModuleCount())) {
                auto *module_ = m_compiler_session->getLoadedModule(i);
                if (std::string(module_->getName()) == desc.module_name)
                    slang_module = module_; 
            }

            if (!slang_module) {
                auto *blob = slang_createBlob(desc.byte_code.data(), desc.byte_code.size());
    
                Slang::ComPtr<slang::IBlob> diagnostics_blob;
                slang_module = m_compiler_session->loadModuleFromSource(
                    desc.module_name.data(), 
                    nullptr, 
                    blob, 
                    diagnostics_blob.writeRef());
                if (diagnostics_blob) {
                    // TODO: fix massage ids
                    Message(!slang_module ? MessageSeverity::eError : MessageSeverity::eWarning, MessageCategory::eShaderCompiler, 
                        MessageID{0}, std::string_view{static_cast<const char *>(diagnostics_blob->getBufferPointer()), diagnostics_blob->getBufferSize()});
                    if (!slang_module) {
                        return Result::eCompileError;
                    }
                }
            }
        }
        return Result::eSuccess;
    }

    Result Device::WriteUniformBufferDescriptor(u32 index, const DnmRHI::Buffer &buffer, Subresource subresource) noexcept {
        BufferSubresource subres(subresource);
        
        if (GetSettings().rhi_validation) {
            if (m_settings.resource_count <= index) {
                return Result::eInvalidParameter;
            }

            if (!buffer.GetDesc().flags.Has(BufferFlagBit::eUniform)) {
                return Result::eInvalidParameter;
            }

            if (!CheckBufferSubresource(*this, buffer, subres)) {
                return Result::eInvalidParameter;
            }
        }

        return IWriteUniformBufferDescriptor(index, buffer, subres);
    }

    Result Device::WriteSampledImageDescriptor(u32 index, const DnmRHI::ImageView &image_view) noexcept {
        if (GetSettings().rhi_validation) {
            if (m_settings.resource_count <= index) {
                return Result::eInvalidParameter;
            }
        }

        return IWriteSampledImageDescriptor(index, image_view);
    }

    Result Device::WriteStorageImageDescriptor(u32 index, const DnmRHI::ImageView &image_view) noexcept {
        if (GetSettings().rhi_validation) {
            if (m_settings.resource_count <= index) {
                return Result::eInvalidParameter;
            }
        }

        return IWriteStorageImageDescriptor(index, image_view);
    }

    Result Device::WriteSamplerDescriptor(u32 index, const SamplerDesc &sampler) noexcept {
        if (GetSettings().rhi_validation) {
            if (m_settings.sampler_count <= index) {
                return Result::eInvalidParameter;
            }
        }

        return IWriteSamplerDescriptor(index, sampler);
    }

    Result Device::SubmitCommandBuffer(const CommandBufferSubmitDesc &desc) noexcept {
        if (GetSettings().rhi_validation) {
            QueueType queue_type{};
            
            if (desc.command_buffers.size() > 0) {
                queue_type = desc.command_buffers[0]->GetDesc().queue_type;
            }

            for (const auto *command_buffer : desc.command_buffers) {
                if (!command_buffer) {
                    return Result::eInvalidParameter;
                }

                if (command_buffer->GetDesc().queue_type != queue_type) {
                    return Result::eInvalidParameter;
                }
            }

            for (const auto &wait_semaphore : desc.wait_semaphores) {
                if (!wait_semaphore.semaphore) {
                    return Result::eInvalidParameter;
                }
            }

            for (const auto &signal_semaphore : desc.signal_semaphores) {
                if (!signal_semaphore.semaphore) {
                    return Result::eInvalidParameter;
                }
            }
        }

        return ISubmitCommandBuffer(desc);
    }

    Result Device::WaitSemaphore(const WaitSemaphoreDesc &desc) noexcept {
        if (GetSettings().rhi_validation) {
            for (const auto &wait_semaphore : desc.semaphores) {
                if (!wait_semaphore.semaphore) {
                    return Result::eInvalidParameter;
                }
            }
        }
        
        return IWaitSemaphore(desc);
    }

    Result Device::Present(const PresentDesc &desc) noexcept {
        if (GetSettings().rhi_validation) {
            if (!desc.swapchain) {
                return Result::eInvalidParameter;
            }
        }

        return IPresent(desc);
    }
}