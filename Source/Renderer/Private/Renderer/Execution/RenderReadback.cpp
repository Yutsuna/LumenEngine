/**
 * @file RenderReadback.cpp
 * @brief Implements the bounded readback path.
 */

#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHICopyDescs.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderReadback.hpp>
#include <utility>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderReadback, Lumen::FRendererError>
Lumen::FRenderReadback::Create ( RHI::IRHIDevice &InDevice, const UInt64 InCapacity ) noexcept
{
    /**
     * INFO: Creates the readback allocator and validates the capacity.
     */

    LUMEN_EXPECT( Allocator, InDevice.CreateReadbackAllocator( InCapacity ) );

    /**
     * INFO: Allocates the readback buffer using the device's readback allocator.
     */

    const RHI::FRHIAllocationDesc AllocationDesc = {
        .Size        = InCapacity,
        .Alignment   = 16ULL,
        .MemoryClass = RHI::ERHIMemoryClass::Readback,
    };
    LUMEN_EXPECT( Allocation, Allocator->Allocate( AllocationDesc ) );

    /**
     * INFO: Validates the allocation result and returns the readback buffer.
     */

    return FRenderReadback( Allocator, Allocation, InCapacity );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderReadback::RecordCopy ( RHI::IRHICommandList &InCommandList,
                                                                                   const TSharedRef<RHI::IRHITexture> &InTexture,
                                                                                   const RHI::FRHIExtent3D &InExtent ) noexcept
{
    /**
     * INFO: Calculates the frame bytes and checks if the capacity is exceeded.
     */

    const UInt64 FrameBytes = static_cast<UInt64>( InExtent.Width ) * static_cast<UInt64>( InExtent.Height ) * 4ULL;
    if ( FrameBytes > Capacity ) [[unlikely]]
    {
        return RendererFailure( ERendererError::CapacityExceeded, "Frame size exceeds the readback capacity." );
    }

    /**
     * INFO: Retrieves the buffer from the allocator.
     */

    LUMEN_EXPECT( Buffer, Allocator->GetBuffer( Allocation ) );

    LUMEN_TRY_EXPECT_ERROR( InCommandList.CopyTextureToBuffer( InTexture, Buffer,
                                                               { .BufferOffset  = 0ULL,
                                                                 .RowPitch      = static_cast<UInt64>( InExtent.Width ) * 4ULL,
                                                                 .SlicePitch    = FrameBytes,
                                                                 .TextureOffset = {},
                                                                 .Extent        = InExtent,
                                                                 .Mip           = 0U,
                                                                 .Layer         = 0U,
                                                                 .Aspect        = RHI::ERHIFormatAspect::Color } ) );

    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderReadback::Map () noexcept
{
    LUMEN_EXPECT( Mapped, Allocator->Map( Allocation ) );

    Data.Emplace( Mapped.MappedData );
    return {};
}

/* */

Lumen::TOptional<Lumen::TSpan<const Lumen::Byte>> Lumen::FRenderReadback::GetData () const noexcept
{
    return Data;
}

/**
 * Private
 */

Lumen::FRenderReadback::FRenderReadback ( TSharedRef<RHI::IRHIReadbackAllocator> InAllocator,
                                          const RHI::FRHIAllocation &InAllocation,
                                          const UInt64 InCapacity ) noexcept
    : Allocator( std::move( InAllocator ) ), Allocation( InAllocation ), Capacity( InCapacity )
{
    /* */
}
