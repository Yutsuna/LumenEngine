/**
 * @file RenderFrameContracts.hpp
 * @brief Composition-root inputs for the first opaque image and its readback.
 */

#pragma once

#include <RendererExport.hpp>

#include <Core/CoreTypes.hpp>

#include <Maths/Matrix.hpp>

#include <String/String.hpp>

#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @enum ERenderShaderFormat
 * @brief Backend-neutral shader input format. The private backend selects the concrete RHI format.
 */
enum class ERenderShaderFormat : UInt8
{
    Null,
    Source,
    Bytecode,
};

/**
 * @struct FForwardInlineConstants
 * @brief Byte layout of the forward pass inline-constant block (`LumenForward` in GLSL).
 */
struct RENDERER_EXPORT FForwardInlineConstants final
{
    Maths::FMat4x4f View;
    Maths::FMat4x4f Projection;
    Maths::FMat4x4f World;
};

static_assert( sizeof( FForwardInlineConstants ) == 192U );
static_assert( offsetof( FForwardInlineConstants, View ) == 0U );
static_assert( offsetof( FForwardInlineConstants, Projection ) == 64U );
static_assert( offsetof( FForwardInlineConstants, World ) == 128U );

/**
 * @struct FRenderShaderSet
 * @brief Portable shader bytes for the opaque forward pass; no backend object is carried.
 * @details Empty bytecode defers the built-in pass until the first registered material seeds its
 *          default pipeline. InlineConstantBytes sizes the whole block and must cover at least
 *          ForwardPassInlineConstantBytes (the FForwardInlineConstants layout); the forward
 *          pass writes the camera pair once per pass and the world matrix before every
 *          proxy draw, and never writes beyond those bytes. Clients loading shader files
 *          should go through ShaderCompiler's FShaderProgramLoader
 *          (LoadForwardPassShaderSet) instead of assembling this set by hand.
 */
struct RENDERER_EXPORT FRenderShaderSet final
{
    /** @brief Inline-constant bytes the forward pass always writes: View, Projection and World. */
    static constexpr UInt32 ForwardPassInlineConstantBytes = static_cast<UInt32>( sizeof( FForwardInlineConstants ) );

    TVector<Byte> VertexBytecode;
    TVector<Byte> PixelBytecode;
    FString VertexEntryPoint   = "main";
    FString PixelEntryPoint    = "main";
    ERenderShaderFormat Format = ERenderShaderFormat::Null;
    UInt32 InlineConstantBytes = ForwardPassInlineConstantBytes;
};

/**
 * @struct FRenderPathTracingShaderSet
 * @brief Compiled shader programs and reflected binding slots for one path tracing session.
 */
struct RENDERER_EXPORT FRenderPathTracingShaderSet final
{
    static constexpr UInt32 ExpectedInlineConstantBytes = 256U;
    static constexpr UInt32 ExpectedSceneBufferCount    = 6U;
    /** Samplers of the trace stage: history colour, history geometry, short history. */
    static constexpr UInt32 AccumulateTextureCount = 3U;
    /** Samplers of the post stage: filter input, geometry, albedo. */
    static constexpr UInt32 ResolveTextureCount = 3U;

    TVector<Byte> VertexBytecode;
    TVector<Byte> AccumulatePixelBytecode;
    TVector<Byte> ResolvePixelBytecode;
    FString VertexEntryPoint     = "main";
    FString AccumulateEntryPoint = "main";
    FString ResolveEntryPoint    = "main";
    ERenderShaderFormat Format   = ERenderShaderFormat::Source;
    UInt32 InlineConstantBytes   = 0U;
    TVector<UInt32> SceneBufferSlots;
    /** Reflected texture units of the trace stage, in increasing order (the order is their meaning). */
    TArray<UInt32, AccumulateTextureCount> AccumulateTextureSlots{ 0U, 1U, 2U };
    /** Reflected texture units of the post stage, in increasing order (the order is their meaning). */
    TArray<UInt32, ResolveTextureCount> ResolveTextureSlots{ 0U, 1U, 2U };
};

/**
 * @struct FRenderFrameReadbackDesc
 * @brief Enables a bounded CPU-visible copy of the rendered target.
 */
struct RENDERER_EXPORT FRenderFrameReadbackDesc final
{
    UInt64 Capacity = 0ULL;
};

} // namespace Lumen
