/**
 * @file RenderAssetTypes.cpp
 * @brief Implementation of contracts for geometry asset registration.
 */

#include <Renderer/Frame/RenderAssetTypes.hpp>

#include <Algo/Any.hpp>

/**
 * Private
 */

namespace
{

/** @brief Squared-length floor: a shorter normal would normalize into a NaN/black pixel in PT. */
inline constexpr Lumen::Float32 MinimumNormalLengthSquared = 1.0E-12F;

} // namespace

/**
 * Public
 */

/**
 * ConvertError
 */

Lumen::FRendererError Lumen::ConvertError ( Lumen::Internal::TErrorTag<Lumen::FRendererError> LUMEN_UNUSED InTag,
                                            const Lumen::ERenderAssetError InError ) noexcept
{
    switch ( InError )
    {
    case Lumen::ERenderAssetError::InvalidDesc:
        return {
            .Code    = Lumen::ERendererError::InvalidDesc,
            .Message = "Geometry must be nonempty triangles referencing existing positions, with matching "
                       "optional colors and normals (finite, non-degenerate), and UInt32-fitting counts.",
        };
    case Lumen::ERenderAssetError::CapacityExceeded:
        return { .Code = Lumen::ERendererError::CapacityExceeded, .Message = "Geometry asset capacity exceeded." };
    case Lumen::ERenderAssetError::RHIError:
        return { .Code = Lumen::ERendererError::RHIError, .Message = "Geometry asset operation failed in the backend." };
    }
    return { .Code = Lumen::ERendererError::RHIError, .Message = "Geometry asset operation failed." };
}

/**
 * FRenderGeometryAssetDesc
 */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderGeometryAssetDesc::Validate () const noexcept
{
    if ( not Id.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "A geometry requires a valid id." );
    }
    LUMEN_TRY( ValidateRenderGeometry( { .Positions = Positions, .Colors = Colors, .Normals = Normals, .Indices = Indices } ) );
    return {};
}

/**
 * FRenderMaterialAssetDesc
 */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderMaterialAssetDesc::Validate () const noexcept
{
    if ( not Id.IsValid() or Shaders.IsValid() == Surface.HasValue() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "A material requires a valid id and exactly one of a shader set or a surface." );
    }
    if ( Surface )
    {
        LUMEN_TRY( Surface->Validate() );
    }

    switch ( Cull )
    {
    case ERenderCullMode::None:
    case ERenderCullMode::Front:
    case ERenderCullMode::Back:
        return {};
    }
    return RendererFailure( ERendererError::InvalidDesc, "Material culling mode is not a defined ERenderCullMode value." );
}

/**
 * FSurfaceDesc
 */

Lumen::Bool Lumen::FSurfaceDesc::IsRefractive () const noexcept
{
    return Transmission > 0.0F and Metallic <= 0.0F;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FSurfaceDesc::Validate () const noexcept
{
    const auto InUnitRange = [] ( const Lumen::Float32 InValue ) noexcept -> Lumen::Bool
    {
        return Lumen::Maths::IsFinite( InValue ) and InValue >= 0.0F and InValue <= 1.0F;
    };

    if ( not BaseColor.IsFinite() or not Emission.IsFinite() or not Lumen::Maths::IsFinite( IOR ) or
         not Lumen::Maths::IsFinite( EmissionStrength ) or not InUnitRange( Metallic ) or not InUnitRange( Roughness ) or
         not InUnitRange( Transmission ) or not InUnitRange( Clearcoat ) ) [[unlikely]]
    {
        return RendererFailure(
            ERendererError::InvalidDesc,
            "Surface values must be finite; Metallic, Roughness, Transmission and Clearcoat must be in [0, 1]." );
    }
    if ( IOR < 1.0F ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Surface IOR must be at least 1." );
    }
    if ( EmissionStrength < 0.0F ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Surface EmissionStrength must not be negative." );
    }
    return {};
}

/**
 * Validate Render Geometry
 */

Lumen::TExpected<void, Lumen::ERenderAssetError>
Lumen::ValidateRenderGeometry ( const Lumen::FRenderGeometrySpans &InSpans ) noexcept
{
    /**
     * INFO: Shape first: nonempty triangles whose optional colors and normals match the position
     *       count, with counts that fit the uploaded UInt32 index layout.
     */

    const USize MaxCount = static_cast<USize>( std::numeric_limits<UInt32>::max() );
    if ( InSpans.Positions.size() < 3ULL or InSpans.Indices.size() < 3ULL or ( InSpans.Indices.size() % 3ULL ) != 0ULL or
         ( not InSpans.Colors.empty() and InSpans.Colors.size() != InSpans.Positions.size() ) or
         ( not InSpans.Normals.empty() and InSpans.Normals.size() != InSpans.Positions.size() ) or
         InSpans.Positions.size() > MaxCount or InSpans.Indices.size() > MaxCount )
    {
        return MakeUnexpected( ERenderAssetError::InvalidDesc );
    }

    /**
     * INFO: Every index must reference an existing position.
     */

    const Bool bHasDanglingIndex = Algo::AnyOf( InSpans.Indices, [&InSpans] ( const UInt32 InIndex ) noexcept -> Bool
    {
        return static_cast<USize>( InIndex ) >= InSpans.Positions.size();
    } );
    if ( bHasDanglingIndex ) [[unlikely]]
    {
        return MakeUnexpected( ERenderAssetError::InvalidDesc );
    }

    /**
     * INFO: Every authored normal must be finite and non-degenerate: "PT normalizes" would turn a
     *       zero/NaN normal into a black pixel, silently. IsFinite comes first so a NaN cannot pass
     *       the squared-length comparison.
     */

    const Bool bHasInvalidNormal = Algo::AnyOf( InSpans.Normals, [] ( const Maths::FVec3f &InNormal ) noexcept -> Bool
    {
        return not InNormal.IsFinite() or InNormal.LengthSquared() <= MinimumNormalLengthSquared;
    } );
    if ( bHasInvalidNormal ) [[unlikely]]
    {
        return MakeUnexpected( ERenderAssetError::InvalidDesc );
    }
    return {};
}

/* */
