/**
 * @file RenderReadback.hpp
 * @brief Bounded CPU-visible copy of the rendered target.
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <RHI/Memory/IRHIReadbackAllocator.hpp>
#include <RHI/Types/RHIExtent.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

namespace Lumen
{

namespace RHI
{
    class IRHIDevice;
    class IRHICommandList;
    class IRHITexture;
} // namespace RHI

/**
 * @class FRenderReadback
 * @brief Records one texture-to-buffer copy per frame and maps the completed range.
 */
class FRenderReadback final
{
public:

    /** @brief Creates the readback allocator and one allocation covering InCapacity bytes. */
    [[nodiscard]] static TExpected<FRenderReadback, ERendererError> Create ( RHI::IRHIDevice &InDevice,
                                                                             UInt64 InCapacity ) noexcept;

    FRenderReadback ( const FRenderReadback & )           = delete;
    FRenderReadback &operator=( const FRenderReadback & ) = delete;
    FRenderReadback ( FRenderReadback && )                = default;
    FRenderReadback &operator=( FRenderReadback && )      = default;
    ~FRenderReadback ()                                   = default;

public:

    /** @brief Records the copy; CapacityExceeded when the frame outgrew the allocation. */
    [[nodiscard]] TExpected<void, ERendererError> RecordCopy ( RHI::IRHICommandList &InCommandList,
                                                               const TSharedRef<RHI::IRHITexture> &InTexture,
                                                               const RHI::FRHIExtent3D &InExtent ) noexcept;
    /** @brief Maps the completed range; the span is valid until the next consumed frame reuses it. */
    [[nodiscard]] TExpected<void, ERendererError> Map () noexcept;
    [[nodiscard]] TOptional<TSpan<const Byte>> GetData () const noexcept;

private:

    FRenderReadback ( TSharedRef<RHI::IRHIReadbackAllocator> InAllocator,
                      const RHI::FRHIAllocation &InAllocation,
                      UInt64 InCapacity ) noexcept;

private:

    TSharedRef<RHI::IRHIReadbackAllocator> Allocator;
    RHI::FRHIAllocation Allocation;
    UInt64 Capacity = 0ULL;
    TOptional<TSpan<const Byte>> Data;
};

} // namespace Lumen
