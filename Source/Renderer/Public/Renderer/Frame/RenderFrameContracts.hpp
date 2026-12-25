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
    Maths::FMat4x4f Projection; /**< Of the device: the projection of the camera through ToDeviceProjection. */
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

    /** @brief True when both stages carry bytecode. */
    [[nodiscard]] Bool IsComplete () const noexcept;
};

/**
 * @enum EPathTracingKernel
 * @brief Compute kernels of the path tracer, in the order a frame may run them.
 * @details A source declares its role with `#pragma lumen_kernel <Name>`, where Name is the enumerator.
 */
enum class EPathTracingKernel : UInt8
{
    CloudNoise = 0U, /**< Bakes the tiled noise the cloud layer samples. Runs once. */
    Reproject,       /**< Carries the history of the pixels about to be traced to the new camera. */
    Trace,           /**< Traces one path per pixel of a slot and blends it into the history. */
    FineWavelet,     /**< First denoising pass, over neighbouring pixels of every slot. */
    CoarseWavelet,   /**< Wider denoising passes, over the pixels of one slot. */
    Compose,         /**< Brings the pixels that were not traced to the new camera. */
    Count,
};

/**
 * @struct FRenderPathTracingShaderSet
 * @brief Compiled shader programs and reflected binding slots for one path tracing session.
 */
struct RENDERER_EXPORT FRenderPathTracingShaderSet final
{
    static constexpr UInt32 ExpectedInlineConstantBytes = 496U;
    static constexpr UInt32 ExpectedSceneBufferCount    = 6U;
    /** Texture units and image units every stage draws its bindings from; a stage may use fewer. */
    static constexpr UInt32 SampledTextureCount = 4U;
    static constexpr UInt32 StorageImageCount   = 5U;
    static constexpr USize KernelCount          = static_cast<USize>( EPathTracingKernel::Count );

    TVector<Byte> VertexBytecode;
    TVector<Byte> PresentPixelBytecode;
    /** Bytecode of each kernel, indexed by EPathTracingKernel. */
    TArray<TVector<Byte>, KernelCount> KernelBytecode{};
    FString EntryPoint         = "main";
    ERenderShaderFormat Format = ERenderShaderFormat::Source;
    UInt32 InlineConstantBytes = 0U;
    TVector<UInt32> SceneBufferSlots;

    /** @brief Whether every stage holds bytecode. */
    [[nodiscard]] Bool IsComplete () const noexcept;
};

/**
 * @enum ERenderRasterProgram
 * @brief Graphics programs of the raster technique.
 * @details Both stages of a program declare it with `#pragma lumen_program <Name>`, where Name is the enumerator. A
 *          stage shared by several programs declares each of them.
 */
enum class ERenderRasterProgram : UInt8
{
    CloudNoise = 0U, /**< Bakes one period of the cloud noise. */
    SkyIrradiance,   /**< Bakes the average sky radiance around every normal. */
    Shadow,          /**< Writes the depth the sun sees: one shadow map per cascade. */
    Surface,         /**< Draws the opaque surfaces in linear radiance. */
    Sky,             /**< Draws the sky where no surface was. */
    Display,         /**< Shows the linear radiance of the scene, the same way as the path tracer. */
    ResolveSamples,  /**< Averages the samples of the multisampled scene (MSAA). */
    Taa,             /**< Averages the scene with the images before it (TAA). */
    Fxaa,            /**< Smooths the edges of the displayed image (FXAA), of either technique. */
    EmitterLights,   /**< Writes the lights the emissive surfaces stand for into a texture the surfaces read. */
    Refraction,      /**< Draws, through glass, the sky bent by it where nothing opaque lies behind. */
    Transmission,    /**< Tints what a glass surface lets through. */
    CloudShadow,     /**< Bakes the shadow of the clouds on the ground, blended over the one before. */
    Count,
};

/**
 * @struct FRenderRasterProgramContract
 * @brief What the stages of one raster program must declare for the renderer to drive it.
 */
struct FRenderRasterProgramContract final
{
    UInt32 InlineConstantBytes  = 0U; /**< Exact size of the frame block, `LumenRasterFrame` in GLSL. */
    UInt32 SampledTextureCount  = 0U; /**< Texture units the stages draw from; a stage may use fewer. */
    UInt32 VertexAttributeCount = 0U; /**< Most vertex attributes the vertex stage may read. */
};

/**
 * @struct FRenderRasterShaderSet
 * @brief Compiled programs of the raster technique.
 */
struct RENDERER_EXPORT FRenderRasterShaderSet final
{
    static constexpr USize ProgramCount = static_cast<USize>( ERenderRasterProgram::Count );
    /** Size of the frame block every raster program declares. */
    static constexpr UInt32 FrameBlockBytes = 512U;
    /** Contract of each program, indexed by ERenderRasterProgram. */
    static constexpr TArray<FRenderRasterProgramContract, ProgramCount> ProgramContracts{ {
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 0U, .VertexAttributeCount = 0U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 1U, .VertexAttributeCount = 0U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 0U, .VertexAttributeCount = 1U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 5U, .VertexAttributeCount = 2U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 1U, .VertexAttributeCount = 0U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 2U, .VertexAttributeCount = 0U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 2U, .VertexAttributeCount = 0U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 4U, .VertexAttributeCount = 0U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 1U, .VertexAttributeCount = 0U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 0U, .VertexAttributeCount = 0U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 1U, .VertexAttributeCount = 2U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 0U, .VertexAttributeCount = 2U },
        { .InlineConstantBytes = FrameBlockBytes, .SampledTextureCount = 1U, .VertexAttributeCount = 0U },
    } };

    /** Shaders of each program, indexed by ERenderRasterProgram. */
    TArray<FRenderShaderSet, ProgramCount> Programs{};

    /** @brief Whether every stage of every program holds bytecode. */
    [[nodiscard]] Bool IsComplete () const noexcept;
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
