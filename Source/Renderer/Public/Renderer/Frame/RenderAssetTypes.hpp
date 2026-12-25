/**
 * @file RenderAssetTypes.hpp
 * @brief Value contracts for geometry asset registration.
 */

#pragma once

#include <RendererExport.hpp>

#include <Core/CoreTypes.hpp>

#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderPipelineState.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Rendering/RenderIds.hpp>
#include <String/String.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

/**
 * @enum ERenderAssetError
 * @brief Failures reported while registering a geometry asset.
 */
enum class ERenderAssetError : UInt8
{
    InvalidDesc,
    CapacityExceeded,
    RHIError,
};

/**
 * @brief Converts an asset validation failure into a renderer-facade failure (ADL hook for the propagation macros).
 * @details Both error types are public, so the overload lives here and every layer validating
 *          geometry shares one conversion instead of folding the enum by hand.
 */
[[nodiscard]] RENDERER_EXPORT FRendererError ConvertError ( Internal::TErrorTag<FRendererError> InTag,
                                                            ERenderAssetError InError ) noexcept;

/**
 * @struct FRenderGeometrySpans
 * @brief Borrowed geometry spans validated as one named bundle (Colors and Normals share a type:
 *        never positional spans).
 */
struct FRenderGeometrySpans final
{
    TSpan<const Maths::FVec3f> Positions;
    TSpan<const Maths::FVec3f> Colors{};
    TSpan<const Maths::FVec3f> Normals{};
    TSpan<const UInt32> Indices;
};

/**
 * @struct FRenderGeometryAssetDesc
 * @brief CPU-side geometry data borrowed for the duration of Register.
 * @details Colors is optional: empty means one white color per position; a non-empty span must
 *          hold exactly one color per position. Only the materials that bring shaders read them.
 *          Normals is optional: empty means that raster derives one per position, the area-weighted
 *          mean of the faces around it, and that path tracing shades each face flat; a non-empty
 *          span must hold exactly one finite, non-degenerate normal per position. Positions, colors
 *          and normals are interleaved at upload.
 */
struct RENDERER_EXPORT FRenderGeometryAssetDesc final
{
    FRenderGeometryId Id;
    TSpan<const Maths::FVec3f> Positions;
    TSpan<const Maths::FVec3f> Colors{};
    TSpan<const Maths::FVec3f> Normals{};
    TSpan<const UInt32> Indices;

    /** @return InvalidDesc without a valid id, or when `ValidateRenderGeometry` refuses the spans. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

/**
 * @struct FSurfaceDesc
 * @brief Physically based surface (principled BSDF subset), authored as data, never as shader code.
 * @details Both techniques shade it with the same lobes. Emission lights the scene: path tracing samples the emissive
 *          triangles, raster stands one sphere light for each emissive mesh.
 *          Metallic wins over Transmission when both are non-zero: `IsRefractive()` is the single
 *          C++ statement of that precedence. Registration validates every value: all finite,
 *          Metallic/Roughness/Transmission/Clearcoat in [0, 1], IOR >= 1 and EmissionStrength >= 0.
 *          Anisotropy is deliberately absent: the geometry contract carries no tangents.
 */
struct RENDERER_EXPORT FSurfaceDesc final
{
    Maths::FVec3f BaseColor  = { 0.8F, 0.8F, 0.8F };
    Float32 Metallic         = 0.0F;
    Float32 Roughness        = 0.5F;
    Float32 Transmission     = 0.0F;
    Float32 IOR              = 1.5F;
    Float32 Clearcoat        = 0.0F;
    Maths::FVec3f Emission   = { 0.0F, 0.0F, 0.0F };
    Float32 EmissionStrength = 0.0F;

    /** @return True when refraction is active; Metallic suppresses Transmission when both are non-zero. */
    [[nodiscard]] Bool IsRefractive () const noexcept;

    /** @return InvalidDesc naming the offending value when a surface leaves its validated range. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

/**
 * @struct FRenderMaterialAssetDesc
 * @brief Session-side material: either a shared shader set or a data-only surface, plus authored culling.
 * @details Strict XOR: exactly one of `Shaders` and `Surface` is authored. The shader set is the
 *          immutable set returned by the shader service (or the session default wrapped once by the
 *          provider), retained by shared ownership so pipeline cache keys derived from its identity
 *          can never dangle. A surface material has no shader set: the programs of the technique
 *          shade it. Without the raster programs (`FRendererDesc::RasterShaders`) it draws through
 *          the pinned session-default pipeline, without a BaseColor tint.
 */
struct RENDERER_EXPORT FRenderMaterialAssetDesc final
{
    FRenderMaterialId Id;
    TSharedPtr<const FRenderShaderSet> Shaders;
    TOptional<FSurfaceDesc> Surface{};
    ERenderCullMode Cull = ERenderCullMode::Back;

    /**
     * @return InvalidDesc without a valid id, with both or neither of Shaders and Surface, with a surface out of its
     *         ranges or with an undefined culling mode.
     */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

/**
 * @brief Validates borrowed geometry spans before any copy or allocation.
 * @details Single shared core used by the first (provider, control-time) and second
 *          (device registry, render-thread) validation barriers. Shape only: nonempty
 *          triangles, matching optional colors, matching optional normals (every normal
 *          finite and non-degenerate), indices referencing existing positions, counts
 *          fitting the uploaded UInt32 layout. Identity, duplicate and capacity checks
 *          stay with the registries that own them.
 */
[[nodiscard]] RENDERER_EXPORT TExpected<void, ERenderAssetError>
ValidateRenderGeometry ( const FRenderGeometrySpans &InSpans ) noexcept;

/**
 * @enum ERenderAssetKind
 * @brief Which dynamic render-thread operation a failure belongs to.
 * @details Technique failures carry the requested `ERenderTechnique` value as their id; post feature and settings
 *          failures carry 0.
 */
enum class ERenderAssetKind : UInt8
{
    Geometry,
    Material,
    Technique,
    PostFeature,
    Settings,
};

/**
 * @struct FRenderAssetFailure
 * @brief One dynamic asset creation failure diagnosed on the render thread.
 * @details Drained by the facade consumer (Runtime provider) and published as a structured
 *          event; the id is the engine-allocated identifier value of the failed asset.
 */
struct FRenderAssetFailure final
{
    ERenderAssetKind Kind = ERenderAssetKind::Geometry;
    UInt64 Id             = 0ULL;
    FString Message;
};

} // namespace Lumen
