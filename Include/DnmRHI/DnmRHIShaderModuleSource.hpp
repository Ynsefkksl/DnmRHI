#pragma once

#include <DnmRHI/Types.hpp>
#include <string_view>

namespace DnmRHI {
    // copied from ./Shaders/DnmRHI.slang
    static constexpr std::string_view c_Dnm_RHI_Shader_Module = R"(
        module DnmRHI;

        #ifdef DnmRHI_Use_Descriptor_Heap
        __intrinsic_op(218)
        [require(spvDescriptorHeapEXT)]
        T __spirvLoadDescriptorFromHeap<T>(uint heap, uint index);

        __intrinsic_op(221)
        [require(spvDescriptorHeapEXT)]
        uint __spirvSamplerHeap();

        __intrinsic_op(220)
        [require(spvDescriptorHeapEXT)]
        uint __spirvResourceHeap();
        #endif

        public interface IBindlessDescriptor {};

        __generic<T, L : IBufferDataLayout = ScalarDataLayout>
        public typealias UniformBuffer = ConstantBuffer<T, L>;

        __generic<T : ITexelElement>
        public typealias ReadonlyImage2D = Texture2D<T>;
        __generic<T : ITexelElement>
        public typealias WritableImage2D = RWTexture2D<T>;
        __generic<T : ITexelElement>
        public typealias WriteonlyImage2D = WTexture2D<T>;

        __generic<T : ITexelElement>
        public typealias ReadonlyImage2DArray = Texture2DArray<T>;
        __generic<T : ITexelElement>
        public typealias WritableImage2DArray = RWTexture2DArray<T>;
        __generic<T : ITexelElement>
        public typealias WriteonlyImage2DArray = WTexture2DArray<T>;

        __generic<T : ITexelElement>
        public typealias ReadonlyImage3D = Texture3D<T>;
        __generic<T : ITexelElement>
        public typealias WritableImage3D = RWTexture3D<T>;
        __generic<T : ITexelElement>
        public typealias WriteonlyImage3D = WTexture3D<T>;

        __generic<T : ITexelElement>
        public typealias ReadonlyImageCube = TextureCube<T>;

        public typealias Sampler = SamplerState;

        __generic<T, L : IBufferDataLayout = Std430DataLayout>
        public extension UniformBuffer<T, L> : IBindlessDescriptor {}

        __generic<T : ITexelElement>
        public extension ReadonlyImage2D<T> : IBindlessDescriptor {}
        __generic<T : ITexelElement>
        public extension WritableImage2D<T> : IBindlessDescriptor {}
        __generic<T : ITexelElement>
        public extension WriteonlyImage2D<T> : IBindlessDescriptor {}

        __generic<T : ITexelElement>
        public extension ReadonlyImage2DArray<T> : IBindlessDescriptor {}
        __generic<T : ITexelElement>
        public extension WritableImage2DArray<T> : IBindlessDescriptor {}
        __generic<T : ITexelElement>
        public extension WriteonlyImage2DArray<T> : IBindlessDescriptor {}

        __generic<T : ITexelElement>
        public extension ReadonlyImage3D<T> : IBindlessDescriptor {}
        __generic<T : ITexelElement>
        public extension WritableImage3D<T> : IBindlessDescriptor {}
        __generic<T : ITexelElement>
        public extension WriteonlyImage3D<T> : IBindlessDescriptor {}

        __generic<T : ITexelElement>
        public extension ReadonlyImageCube<T> : IBindlessDescriptor {}

        public extension Sampler : IBindlessDescriptor {}

        #ifndef DnmRHI_Use_Descriptor_Heap
            [vk::binding(0, 0)]
            [require(spirv)]
            __DynamicResource<__DynamicResourceKind.Sampler> __DnmRHI_SpirV_Sampler_Set__[];

            [vk::binding(0, 1)]
            [require(spirv)]
            __DynamicResource<__DynamicResourceKind.General> __DnmRHI_SpirV_Resource_Set__[];
        #endif

        [ForceInline]
        public T GetBindless<T>(uint index)
            where T : IOpaqueDescriptor, IBindlessDescriptor {
            __target_switch
            {
                case spirv:
                {
        #ifdef DnmRHI_Use_Descriptor_Heap
                    if (T.kind == DescriptorKind.Sampler)
                        return __spirvLoadDescriptorFromHeap<T>(__spirvSamplerHeap(), index);
                    else
                        return __spirvLoadDescriptorFromHeap<T>(__spirvResourceHeap(), index);
        #else
                    if (T.kind == DescriptorKind.Sampler)
                        return __DnmRHI_SpirV_Sampler_Set__[index].asOpaqueDescriptor<T>();
                    else
                        return __DnmRHI_SpirV_Resource_Set__[index].asOpaqueDescriptor<T>();
        #endif
                }
                case hlsl:
                {
                    if (T.kind == DescriptorKind.Sampler)
                        return __loadSamplerDescriptorFromHeap<T>(index);
                    else
                        return __loadResourceDescriptorFromHeap<T>(index);
                }
            }
        }

        public typealias i8 = int8_t;
        public typealias i16 = int16_t;
        public typealias i32 = int32_t;
        public typealias i64 = int64_t;

        // TODO: this is bad
        public typealias int_in_out =
        #ifdef DnmRHI_Input_Output16
            i16;
        #else
            i32;
        #endif

        public typealias i8_2 = vector<i8, 2>;
        public typealias i8_3 = vector<i8, 3>;
        public typealias i8_4 = vector<i8, 4>;

        public typealias i16_2 = vector<i16, 2>;
        public typealias i16_3 = vector<i16, 3>;
        public typealias i16_4 = vector<i16, 4>;

        public typealias i32_2 = vector<i32, 2>;
        public typealias i32_3 = vector<i32, 3>;
        public typealias i32_4 = vector<i32, 4>;

        public typealias int_2_in_out = vector<int_in_out, 2>;
        public typealias int_3_in_out = vector<int_in_out, 3>;
        public typealias int_4_in_out = vector<int_in_out, 4>;

        public typealias u8 = uint8_t;
        public typealias u16 = uint16_t;
        public typealias u32 = uint32_t;
        public typealias u64 = uint64_t;

        // TODO: this is bad
        public typealias uint_in_out =
        #ifdef DnmRHI_Input_Output16
            u16;
        #else
            u32;
        #endif

        public typealias u8_2 = vector<u8, 2>;
        public typealias u8_3 = vector<u8, 3>;
        public typealias u8_4 = vector<u8, 4>;

        public typealias u16_2 = vector<u16, 2>;
        public typealias u16_3 = vector<u16, 3>;
        public typealias u16_4 = vector<u16, 4>;

        public typealias u32_2 = vector<u32, 2>;
        public typealias u32_3 = vector<u32, 3>;
        public typealias u32_4 = vector<u32, 4>;

        public typealias uint_2_in_out = vector<uint_in_out, 2>;
        public typealias uint_3_in_out = vector<uint_in_out, 3>;
        public typealias uint_4_in_out = vector<uint_in_out, 4>;

        public typealias f16 = float16_t;
        public typealias f32 = float32_t;

        public typealias fp = f32;

        // TODO: this is bad
        public typealias fp_in_out =
        #ifdef DnmRHI_Input_Output16
            f16;
        #else
            f32;
        #endif

        public typealias f16_2 = vector<f16, 2>;
        public typealias f16_3 = vector<f16, 3>;
        public typealias f16_4 = vector<f16, 4>;

        public typealias f32_2 = vector<f32, 2>;
        public typealias f32_3 = vector<f32, 3>;
        public typealias f32_4 = vector<f32, 4>;

        public typealias fp_2 = vector<fp, 2>;
        public typealias fp_3 = vector<fp, 3>;
        public typealias fp_4 = vector<fp, 4>;

        public typealias fp_2_in_out = vector<fp_in_out, 2>;
        public typealias fp_3_in_out = vector<fp_in_out, 3>;
        public typealias fp_4_in_out = vector<fp_in_out, 4>;

        public typealias f16_2_2 = matrix<f16, 2, 2>;
        public typealias f16_2_3 = matrix<f16, 2, 3>;
        public typealias f16_2_4 = matrix<f16, 2, 4>;

        public typealias f16_3_2 = matrix<f16, 3, 2>;
        public typealias f16_3_3 = matrix<f16, 3, 3>;
        public typealias f16_3_4 = matrix<f16, 3, 4>;

        public typealias f16_4_2 = matrix<f16, 4, 2>;
        public typealias f16_4_3 = matrix<f16, 4, 3>;
        public typealias f16_4_4 = matrix<f16, 4, 4>;

        public typealias f32_2_2 = matrix<f32, 2, 2>;
        public typealias f32_2_3 = matrix<f32, 2, 3>;
        public typealias f32_2_4 = matrix<f32, 2, 4>;

        public typealias f32_3_2 = matrix<f32, 3, 2>;
        public typealias f32_3_3 = matrix<f32, 3, 3>;
        public typealias f32_3_4 = matrix<f32, 3, 4>;

        public typealias f32_4_2 = matrix<f32, 4, 2>;
        public typealias f32_4_3 = matrix<f32, 4, 3>;
        public typealias f32_4_4 = matrix<f32, 4, 4>;

        public typealias fp_2_2 = matrix<fp, 2, 2>;
        public typealias fp_2_3 = matrix<fp, 2, 3>;
        public typealias fp_2_4 = matrix<fp, 2, 4>;

        public typealias fp_3_2 = matrix<fp, 3, 2>;
        public typealias fp_3_3 = matrix<fp, 3, 3>;
        public typealias fp_3_4 = matrix<fp, 3, 4>;

        public typealias fp_4_2 = matrix<fp, 4, 2>;
        public typealias fp_4_3 = matrix<fp, 4, 3>;
        public typealias fp_4_4 = matrix<fp, 4, 4>;

        public typealias fp_2_2_in_out = matrix<fp_in_out, 2, 2>;
        public typealias fp_2_3_in_out = matrix<fp_in_out, 2, 3>;
        public typealias fp_2_4_in_out = matrix<fp_in_out, 2, 4>;

        public typealias fp_3_2_in_out = matrix<fp_in_out, 3, 2>;
        public typealias fp_3_3_in_out = matrix<fp_in_out, 3, 3>;
        public typealias fp_3_4_in_out = matrix<fp_in_out, 3, 4>;

        public typealias fp_4_2_in_out = matrix<fp_in_out, 4, 2>;
        public typealias fp_4_3_in_out = matrix<fp_in_out, 4, 3>;
        public typealias fp_4_4_in_out = matrix<fp_in_out, 4, 4>;

        public struct IndirectDrawIndexedCommand {
            u32 index_count;
            u32 instance_count;
            u32 first_index;
            i32 vertex_offset;
            u32 first_instance;
        };

        public struct IndirectDrawCommand {
            u32 vertex_count;
            u32 instance_count;
            u32 first_vertex;
            u32 first_instance;
        };
    )";
}