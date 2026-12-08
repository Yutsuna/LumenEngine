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
 *          The inline constant block starts with three 64-byte matrices.
 *          View at offset 0,
 *          Projection at offset 64,
 *          and the per-proxy World at offset 128
 *          Each stored as the bytes of a Maths::FMat4x4f, matching one GLSL std140 mat4.
 *          InlineConstantBytes sizes the whole
 *          block and must cover at least those 192 bytes; the forward pass writes the camera
 *          pair once per pass and the world matrix before every proxy draw.
 */
struct RENDERER_EXPORT FRenderShaderSet final
{
    TVector<Byte> VertexBytecode;
    TVector<Byte> PixelBytecode;
    FString VertexEntryPoint   = "Main";
    FString PixelEntryPoint    = "Main";
    ERenderShaderFormat Format = ERenderShaderFormat::Null;
    UInt32 InlineConstantBytes = 192U;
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
