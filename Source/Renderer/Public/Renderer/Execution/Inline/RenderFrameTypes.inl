/**
 * @file RenderFrameTypes.inl
 * @brief Inline validation of the render session value contracts.
 */

#pragma once

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <Maths/Scalar.hpp>

/**
 * Public
 */

/**
 * FRenderExtent3D
 */

constexpr Lumen::Bool Lumen::FRenderExtent3D::IsValid () const noexcept
{
    return Width > 0U and Height > 0U and Depth > 0U;
}

/**
 * FRenderCommand
 */

constexpr Lumen::FRenderCommand Lumen::FRenderCommand::MakeRender ( const FRenderFrameRequest InRequest ) noexcept
{
    FRenderCommand Command;
    Command.Type  = ERenderCommandType::RenderLatest;
    Command.Frame = InRequest;
    return Command;
}

/* */

constexpr Lumen::FRenderCommand Lumen::FRenderCommand::MakeResize ( const FRenderExtent3D InExtent ) noexcept
{
    FRenderCommand Command;
    Command.Type   = ERenderCommandType::Resize;
    Command.Extent = InExtent;
    return Command;
}

/* */

constexpr Lumen::FRenderCommand Lumen::FRenderCommand::MakeSimple ( const ERenderCommandType InType ) noexcept
{
    FRenderCommand Command;
    Command.Type = InType;
    return Command;
}

/**
 * ERenderTechniqueMask
 */

constexpr Lumen::ERenderTechniqueMask Lumen::ToTechniqueMask ( const ERenderTechnique InTechnique ) noexcept
{
    return InTechnique == ERenderTechnique::PathTracing ? ERenderTechniqueMask::PathTracing : ERenderTechniqueMask::Raster;
}

/* */

constexpr Lumen::Bool Lumen::Contains ( const ERenderTechniqueMask InMask, const ERenderTechnique InTechnique ) noexcept
{
    return ( InMask & ToTechniqueMask( InTechnique ) ) != ERenderTechniqueMask::None;
}

/* */

constexpr Lumen::ERenderTechniqueMask Lumen::ResolveAllowedTechniques ( const ERenderTechniqueMask InDeclared,
                                                                        const ERenderTechnique InInitial ) noexcept
{
    return InDeclared | ToTechniqueMask( InInitial );
}

/* */

inline Lumen::TExpected<void, Lumen::FRendererError> Lumen::ValidateTechnique ( const ERenderTechnique InTechnique ) noexcept
{
    switch ( InTechnique )
    {
    case ERenderTechnique::Raster:
    case ERenderTechnique::PathTracing:
        return {};
    }
    return RendererFailure( ERendererError::InvalidDesc, "The technique is not a defined ERenderTechnique value." );
}

/* */

inline Lumen::TExpected<void, Lumen::FRendererError> Lumen::ValidateTechniqueMask ( const ERenderTechniqueMask InMask ) noexcept
{
    constexpr ERenderTechniqueMask Known = ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing;
    if ( ( InMask & ~Known ) != ERenderTechniqueMask::None ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "The allowed techniques hold a bit that is not a defined ERenderTechniqueMask value." );
    }
    return {};
}

/**
 * RenderFailure
 */

inline Lumen::TUnexpected<Lumen::FRendererError> Lumen::RendererFailure ( const ERendererError InCode,
                                                                          FString InMessage ) noexcept
{
    return MakeUnexpected<FRendererError>( { .Code = InCode, .Message = std::move( InMessage ) } );
}

/**
 * FRenderEnvironment
 */

inline Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderEnvironment::Validate () const noexcept
{
    constexpr Float32 MinimumSunDirectionLengthSquared = 1.0e-12F;

    if ( not SunDirection.IsFinite() or not SunColor.IsFinite() or not Lumen::Maths::IsFinite( SunCosAngularRadius ) or
         not Lumen::Maths::IsFinite( Turbidity ) or not Lumen::Maths::IsFinite( CloudCoverage ) or
         not Lumen::Maths::IsFinite( CloudDensity ) or not Lumen::Maths::IsFinite( CloudAltitude ) or
         not Lumen::Maths::IsFinite( CloudThickness ) or not Lumen::Maths::IsFinite( CloudWindOffset ) ) [[unlikely]]
    {
        return Lumen::RendererFailure( ERendererError::InvalidDesc, "Environment values must all be finite." );
    }
    if ( SunDirection.LengthSquared() <= MinimumSunDirectionLengthSquared ) [[unlikely]]
    {
        return Lumen::RendererFailure( ERendererError::InvalidDesc, "Environment sun direction must be non-degenerate." );
    }
    if ( SunColor.X < 0.0F or SunColor.Y < 0.0F or SunColor.Z < 0.0F ) [[unlikely]]
    {
        return Lumen::RendererFailure( ERendererError::InvalidDesc, "Environment sun color must not be negative." );
    }
    if ( SunCosAngularRadius <= 0.0F or SunCosAngularRadius > 1.0F ) [[unlikely]]
    {
        return Lumen::RendererFailure( ERendererError::InvalidDesc, "Environment sun cosine angular radius must be in (0, 1]." );
    }
    if ( Turbidity < 1.0F ) [[unlikely]]
    {
        return Lumen::RendererFailure( ERendererError::InvalidDesc, "Environment turbidity must be at least 1." );
    }
    if ( CloudCoverage < 0.0F or CloudCoverage > 1.0F ) [[unlikely]]
    {
        return Lumen::RendererFailure( ERendererError::InvalidDesc, "Environment cloud coverage must be in [0, 1]." );
    }
    if ( CloudDensity < 0.0F or CloudAltitude < 0.0F or CloudThickness <= 0.0F ) [[unlikely]]
    {
        return Lumen::RendererFailure( ERendererError::InvalidDesc,
                                       "Environment cloud density/altitude must be non-negative and thickness > 0." );
    }
    return {};
}
