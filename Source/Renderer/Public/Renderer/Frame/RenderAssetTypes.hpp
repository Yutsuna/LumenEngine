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
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Rendering/RenderIds.hpp>
#include <String/String.hpp>
#include <Templates/Expected.hpp>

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
 * @enum ERenderCullMode
 * @brief Backend-neutral face culling authored by a material.
 * @details Mapped explicitly to the private RHI rasterizer state by the forward pass;
 *          never cast across the boundary.
 */
enum class ERenderCullMode : UInt8
{
    None,
    Front,
    Back,
};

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
 *          hold exactly one color per position. The built-in forward pass consumes the colors as
 *          its second vertex attribute, interleaved with the positions at upload. Normals is
 *          optional: empty means no authored normals; a non-empty span must hold exactly one
 *          finite, non-degenerate normal per position. The forward pass ignores the normals:
 *          the uploaded vertex layout stays position+color.
 */
struct FRenderGeometryAssetDesc final
{
    FRenderGeometryId Id;
    TSpan<const Maths::FVec3f> Positions;
    TSpan<const Maths::FVec3f> Colors{};
    TSpan<const Maths::FVec3f> Normals{};
    TSpan<const UInt32> Indices;
};

/**
 * @struct FRenderMaterialAssetDesc
 * @brief Session-side material: the shared shader set and authored culling for one material id.
 * @details The shader set is the immutable set returned by the shader service (or the session
 *          default wrapped once by the provider); it is retained by shared ownership so pipeline
 *          cache keys derived from its identity can never dangle.
 */
struct FRenderMaterialAssetDesc final
{
    FRenderMaterialId Id;
    TSharedPtr<const FRenderShaderSet> Shaders;
    ERenderCullMode Cull = ERenderCullMode::Back;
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
 * @brief Which asset registry a failure belongs to.
 */
enum class ERenderAssetKind : UInt8
{
    Geometry,
    Material,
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
