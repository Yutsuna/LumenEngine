/**
 * @file RHIDepthStencilState.hpp
 * @brief Defines depth and stencil state.
 */

#pragma once

#include <RHI/Resources/RHISamplerDesc.hpp>
#include <RHI/Types/RHIError.hpp>
#include <RHIExport.hpp>

namespace Lumen
{

namespace RHI
{

    /**
     * @enum ERHIStencilOp
     * @brief Operations applied after stencil tests.
     */
    enum class ERHIStencilOp : UInt8
    {
        Keep,
        Zero,
        Replace,
        IncrementClamp,
        DecrementClamp,
        Invert,
        IncrementWrap,
        DecrementWrap,
    };

    /**
     * @struct FRHIStencilState
     * @brief Comparison and operations for one stencil face.
     */
    struct FRHIStencilState
    {
        ERHIStencilOp FailOp        = ERHIStencilOp::Keep;
        ERHIStencilOp DepthFailOp   = ERHIStencilOp::Keep;
        ERHIStencilOp PassOp        = ERHIStencilOp::Keep;
        ERHICompareFunction Compare = ERHICompareFunction::Always;

        /** @brief Whether both faces test and update the stencil the exact same way. */
        [[nodiscard]] constexpr Bool operator==( const FRHIStencilState &InOther ) const noexcept = default;
    };

    /**
     * @struct FRHIDepthStencilState
     * @brief Depth test/write and two-sided stencil state.
     */
    struct RHI_EXPORT FRHIDepthStencilState
    {
        Bool bDepthTest                  = false;
        Bool bDepthWrite                 = false;
        Bool bStencilTest                = false;
        ERHICompareFunction DepthCompare = ERHICompareFunction::LessEqual;
        FRHIStencilState Front;
        FRHIStencilState Back;

        /** @return Success for defined enum values. */
        [[nodiscard]] FRHIExpected Validate () const noexcept;
    };

} // namespace RHI

} // namespace Lumen
