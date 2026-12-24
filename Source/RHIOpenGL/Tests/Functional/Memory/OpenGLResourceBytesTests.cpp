/**
 * @file OpenGLResourceBytesTests.cpp
 * @brief What OpenGL counts as video memory, where it differs from the portable contract.
 */

#include <Device/RHIConformanceDeviceFactory.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIHeap.hpp>
#include <RHI/Memory/RHIAllocation.hpp>
#include <RHI/Memory/RHIHeapDesc.hpp>
#include <RHI/Resources/IRHITexture.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace RHIOpenGL
{

    namespace
    {

        const RHI::FRHITextureDesc LayeredTexture{ .Extent         = { 32U, 16U, 1U },
                                                   .Format         = RHI::ERHIFormat::RGBA8Unorm,
                                                   .LayerCount     = 3U,
                                                   .Usage          = RHI::ERHIResourceUsage::ShaderResource,
                                                   .OptimizedClear = {} };

        constexpr UInt64 LayeredTextureBytes = 32ULL * 16ULL * 4ULL * 3ULL;

    } // namespace

    LUMEN_TEST( OpenGLResourceBytes, CountsEveryLayerOfATexture )
    {
        const auto Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
        LUMEN_CHECK_HAS_VALUE( Device );
        const UInt64 Start = ( *Device )->GetResourceBytes();
        const auto Texture = ( *Device )->CreateTexture( LayeredTexture );
        LUMEN_CHECK_HAS_VALUE( Texture );
        LUMEN_CHECK_EQ( ( *Device )->GetResourceBytes() - Start, LayeredTextureBytes );
    }

    LUMEN_TEST( OpenGLResourceBytes, APlacedTextureHasItsOwnStorage )
    {
        const auto Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
        LUMEN_CHECK_HAS_VALUE( Device );
        const auto Heap = ( *Device )->CreateHeap( { .Size = 1ULL << 20U, .MemoryClass = RHI::ERHIMemoryClass::DeviceLocal } );
        LUMEN_CHECK_HAS_VALUE( Heap );
        const UInt64 Start = ( *Device )->GetResourceBytes();
        const auto Placed =
            ( *Device )->CreatePlacedTexture( LayeredTexture, *Heap,
                                              RHI::FRHIAllocation{ .Id          = RHI::FRHIAllocationId{ 1ULL },
                                                                   .Offset      = 0ULL,
                                                                   .Size        = 1ULL << 20U,
                                                                   .Alignment   = 4096ULL,
                                                                   .MemoryClass = RHI::ERHIMemoryClass::DeviceLocal,
                                                                   .Heap        = Heap->Get() } );
        LUMEN_CHECK_HAS_VALUE( Placed );
        LUMEN_CHECK_EQ( ( *Device )->GetResourceBytes() - Start, LayeredTextureBytes );
    }

    LUMEN_TEST( OpenGLResourceBytes, ARefusedAllocationIsNotCounted )
    {
        const auto Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
        LUMEN_CHECK_HAS_VALUE( Device );
        const UInt64 Start = ( *Device )->GetResourceBytes();

        /** 64 samples are more than drivers offer, and the RHI leaves that check to them. Some accept any size of heap. */
        const auto Texture = ( *Device )->CreateTexture( { .Extent         = { 32U, 16U, 1U },
                                                           .Format         = RHI::ERHIFormat::RGBA8Unorm,
                                                           .SampleCount    = RHI::ERHISampleCount::Count64,
                                                           .Usage          = RHI::ERHIResourceUsage::RenderTarget,
                                                           .OptimizedClear = {} } );
        LUMEN_CHECK_HAS_ERROR( Texture );
        LUMEN_CHECK_EQ( Texture.Error().Code, RHI::ERHIErrorCode::BackendFailure );
        LUMEN_CHECK_EQ( ( *Device )->GetResourceBytes(), Start );
    }

} // namespace RHIOpenGL

} // namespace Lumen
