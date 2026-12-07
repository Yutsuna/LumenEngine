/**
 * @file RenderReadback.cpp
 * @brief Implements the bounded readback path.
 */

#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHICopyDescs.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <Renderer/Execution/RenderExecutionError.hpp>
#include <Renderer/Execution/RenderReadback.hpp>
#include <utility>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderReadback, Lumen::ERendererError>
Lumen::FRenderReadback::Create ( RHI::IRHIDevice &InDevice, const UInt64 InCapacity ) noexcept
{
    /**
     * INFO: Creates the readback allocator and validates the capacity.
     */

    const TExpected<TSharedRef<RHI::IRHIReadbackAllocator>, RHI::FRHIError> AllocatorResult =
        InDevice.CreateReadbackAllocator( InCapacity );
    if ( not AllocatorResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }

    /**
     * INFO: Allocates the readback buffer using the device's readback allocator.
     */

    const RHI::FRHIAllocationDesc AllocationDesc = {
        .Size        = InCapacity,
        .Alignment   = 16ULL,
        .MemoryClass = RHI::ERHIMemoryClass::Readback,
    };
    const TExpected<RHI::FRHIAllocation, RHI::FRHIError> AllocationResult = ( *AllocatorResult )->Allocate( AllocationDesc );

    /**
     * INFO: Validates the allocation result and returns the readback buffer.
     */

    if ( not AllocationResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }
    return FRenderReadback( *AllocatorResult, *AllocationResult, InCapacity );
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRenderReadback::RecordCopy ( RHI::IRHICommandList &InCommandList,
                                                                                   const TSharedRef<RHI::IRHITexture> &InTexture,
                                                                                   const RHI::FRHIExtent3D &InExtent ) noexcept
{
    /**
     * INFO: Calculates the frame bytes and checks if the capacity is exceeded.
     */

    const UInt64 FrameBytes = static_cast<UInt64>( InExtent.Width ) * static_cast<UInt64>( InExtent.Height ) * 4ULL;
    if ( FrameBytes > Capacity ) [[unlikely]]
    {
        return MakeUnexpected( ERendererError::CapacityExceeded );
    }

    /**
     * INFO: Retrieves the buffer from the allocator.
     */

    TExpected<TSharedRef<RHI::IRHIBuffer>, RHI::FRHIError> BufferResult = Allocator->GetBuffer( Allocation );

    if ( not BufferResult or not InCommandList.CopyTextureToBuffer( InTexture, *BufferResult,
                                                                    { .BufferOffset = 0ULL,
                                                                      .RowPitch   = static_cast<UInt64>( InExtent.Width ) * 4ULL,
                                                                      .SlicePitch = FrameBytes,
                                                                      .TextureOffset = {},
                                                                      .Extent        = InExtent,
                                                                      .Mip           = 0U,
                                                                      .Layer         = 0U,
                                                                      .Aspect = RHI::ERHIFormatAspect::Color } ) ) [[unlikely]]
    {
        return RenderRHIError();
    }

    return {};
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRenderReadback::Map () noexcept
{
    const TExpected<RHI::FRHIReadbackAllocation, RHI::FRHIError> Mapped = Allocator->Map( Allocation );
    if ( not Mapped ) [[unlikely]]
    {
        return RenderRHIError();
    }

    Data.Emplace( Mapped->MappedData );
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
