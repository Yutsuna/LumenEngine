/**
 * @file RHILimits.hpp
 * @brief Defines quantitative device limits.
 */
#pragma once

#include <Core/CoreTypes.hpp>
#include <RHI/Types/RHIError.hpp>
#include <RHIExport.hpp>

namespace Lumen
{

namespace RHI
{

    /**
     * @struct FRHILimits
     * @brief Quantitative limits guaranteed by an adapter or device.
     */
    struct RHI_EXPORT FRHILimits
    {
        UInt64 MaxBufferSize           = 0ULL;
        UInt32 MaxTextureDimension1D   = 0U;
        UInt32 MaxTextureDimension2D   = 0U;
        UInt32 MaxTextureDimension3D   = 0U;
        UInt32 MaxTextureArrayLayers   = 0U;
        UInt32 MaxColorAttachments     = 0U;
        UInt32 MaxColorSamples         = 0U; /**< Samples per pixel of a color texture, one without multisampling. */
        UInt32 MaxDepthSamples         = 0U; /**< Samples per pixel of a depth-stencil texture. */
        UInt32 MaxBindingSets          = 0U;
        UInt32 MaxDescriptorsPerSet    = 0U;
        UInt32 MaxInlineConstantBytes  = 0U;
        UInt32 MaxVertexAttributes     = 0U;
        UInt32 MaxVertexBuffers        = 0U;
        UInt32 MaxComputeWorkgroupSize = 0U;
        UInt64 MinBufferAlignment      = 1ULL;
        UInt64 MinTextureRowAlignment  = 1ULL;
        UInt64 TimestampPeriod         = 1ULL;

        /** @return Success when all limits are internally coherent. */
        [[nodiscard]] FRHIExpected Validate () const noexcept;
    };

} // namespace RHI

} // namespace Lumen
