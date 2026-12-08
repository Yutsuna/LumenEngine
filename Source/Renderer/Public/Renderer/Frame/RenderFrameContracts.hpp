/**
 * @file RenderFrameContracts.hpp
 * @brief Composition-root inputs for the first opaque image and its readback.
 */

#pragma once

#include <RendererExport.hpp>

#include <Core/CoreTypes.hpp>

#include <String/String.hpp>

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
 * @struct FRenderShaderSet
 * @brief Portable shader bytes for the opaque forward pass; no backend object is carried.
 * @details Empty bytecode disables the forward pass and keeps the clear-only slice.
 *          The inline constant block starts with three 64-byte matrices: View at offset 0,
 *          Projection at offset 64 and the per-proxy World at offset 128, each stored as the
 *          bytes of a Maths::FMat4x4f, matching one GLSL std140 mat4. InlineConstantBytes
 *          sizes the whole block and must cover at least ForwardPassInlineConstantBytes;
 *          the forward pass writes the camera pair once per pass and the world matrix
 *          before every proxy draw, and never writes beyond those bytes. Clients loading
 *          shader files should go through ShaderCompiler's FShaderProgramLoader
 *          (LoadForwardPassShaderSet) instead of assembling this set by hand.
 */
struct RENDERER_EXPORT FRenderShaderSet final
{
    /** @brief Inline-constant bytes the forward pass always writes: View, Projection and World. */
    static constexpr UInt32 ForwardPassInlineConstantBytes = 192U;

    TVector<Byte> VertexBytecode;
    TVector<Byte> PixelBytecode;
    FString VertexEntryPoint   = "main";
    FString PixelEntryPoint    = "main";
    ERenderShaderFormat Format = ERenderShaderFormat::Null;
    UInt32 InlineConstantBytes = ForwardPassInlineConstantBytes;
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
