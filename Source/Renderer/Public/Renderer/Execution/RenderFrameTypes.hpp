/**
 * @file RenderFrameTypes.hpp
 * @brief Value contracts exchanged with the render executor.
 */

#pragma once

#include <Concepts/TriviallyCopyable.hpp>
#include <Core/CoreTypes.hpp>
#include <Core/EnumFlags.hpp>

#include <Maths/Vec.hpp>
#include <String/String.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Unexpected.hpp>

#include <utility>

namespace Lumen
{

/**
 * @struct FRenderExtent3D
 * @brief Backend-neutral render target extent. No RHI type crosses this boundary.
 */
struct FRenderExtent3D final
{
    UInt32 Width  = 1U;
    UInt32 Height = 1U;
    UInt32 Depth  = 1U;

    [[nodiscard]] constexpr Bool IsValid () const noexcept;

    friend constexpr auto operator<=>( const FRenderExtent3D &, const FRenderExtent3D & ) = default;
};

/**
 * @enum ERenderCommandType
 * @brief Bounded set of commands accepted by the render executor.
 */
enum class ERenderCommandType : UInt8
{
    RenderLatest,
    Resize,
    RecreateDevice,
    Shutdown,
    AssetsChanged,
};

/**
 * @struct FRenderFrameRequest
 * @brief Frame index paired with the latest published snapshot sequence.
 */
struct FRenderFrameRequest
{
    UInt64 FrameIndex       = 0ULL;
    UInt64 SnapshotSequence = 0ULL;
};

/**
 * @struct FRenderCommand
 * @brief Trivially copyable render request, resize or control command.
 */
struct FRenderCommand
{
    ERenderCommandType Type = ERenderCommandType::RenderLatest;
    FRenderFrameRequest Frame{};
    FRenderExtent3D Extent{};

    [[nodiscard]] static constexpr FRenderCommand MakeRender ( const FRenderFrameRequest InRequest ) noexcept;
    [[nodiscard]] static constexpr FRenderCommand MakeResize ( const FRenderExtent3D InExtent ) noexcept;
    [[nodiscard]] static constexpr FRenderCommand MakeSimple ( const ERenderCommandType InType ) noexcept;
};

/**
 * @enum ERendererBackend
 * @brief Backend selected by the engine configuration and Renderer facade.
 */
enum class ERendererBackend : UInt8
{
    Auto,
    OpenGL,
    Vulkan,
    Null,
};

/**
 * @enum ERendererError
 * @brief Failures reported by the public renderer facade and service sessions.
 */
enum class ERendererError : UInt8
{
    InvalidDesc,
    AlreadyRunning,
    NotRunning,
    CapabilityUnsupported,
    RHICreationFailed,
    ExecutorFailed,
    QueueFull,
    GeometryFailed,
    CapacityExceeded,
    RHIError,           /**< Runtime RHI failure (record, submit, acquire, present). */
    SwapchainOutOfDate, /**< Presentation surface must be recreated. */
    GraphFailed,        /**< Frame graph declaration or compilation rejected. */
    InvalidState,       /**< Operation is not valid in the current lifecycle state. */
    ShaderFailed,       /**< Shader service rejected a program; the message carries its located diagnostic. */
};

/**
 * @struct FRendererError
 * @brief Structured facade failure: stable category plus the original diagnostic message.
 * @details Internal layers keep their structured errors (FRHIError, FRenderError, …) and convert
 *          exactly once into this type at the facade boundary (see the `ConvertError` overloads
 *          used by `LUMEN_EXPECT`). Compare `Code` for category checks; `Message` carries the
 *          operation context and the origin diagnostic.
 */
struct FRendererError final
{
    ERendererError Code = ERendererError::RHIError;
    FString Message;

    friend bool operator==( const FRendererError &, const FRendererError & ) = default;
};

/** @brief Creates a facade failure at its point of origin (validation, state checks). */
[[nodiscard]] inline TUnexpected<FRendererError> RendererFailure ( const ERendererError InCode, FString InMessage ) noexcept;

/**
 * @enum ERenderTechnique
 * @brief Shading technique of a session: chosen at Start, then switchable among the allowed ones.
 */
enum class ERenderTechnique : UInt8
{
    Raster,
    PathTracing,
};

/**
 * @enum ERenderTechniqueMask
 * @brief Set of techniques a session may run (bitmask over ERenderTechnique).
 * @details Declared at Start through FRendererDesc::AllowedTechniques: it decides which resources
 *          the session prepares up front (CPU geometry copies for path tracing, validated shader
 *          sets) so a later FRenderer::RequestTechnique never has to fail for a missing prerequisite.
 */
enum class ERenderTechniqueMask : UInt8
{
    None        = 0U,
    Raster      = 1U << 0U,
    PathTracing = 1U << 1U,
};
LUMEN_ENUM_FLAGS( ERenderTechniqueMask )

/** @brief Single-technique mask of InTechnique. */
[[nodiscard]] constexpr ERenderTechniqueMask ToTechniqueMask ( ERenderTechnique InTechnique ) noexcept;

/** @brief True when InMask contains InTechnique. */
[[nodiscard]] constexpr Bool Contains ( ERenderTechniqueMask InMask, ERenderTechnique InTechnique ) noexcept;

/** @brief Techniques a session really allows: the declared mask plus the one it starts with. */
[[nodiscard]] constexpr ERenderTechniqueMask ResolveAllowedTechniques ( ERenderTechniqueMask InDeclared,
                                                                        ERenderTechnique InInitial ) noexcept;

/**
 * @struct FPathTracingDesc
 * @brief Integrator budget of one path tracing session; validated at session open.
 */
struct FPathTracingDesc final
{
    UInt32 MaxBounces    = 8U;    /**< 1..32 (compile-time loop bound in the shader). */
    UInt32 TargetSamples = 1024U; /**< Accumulation stops here; 0 = never. Ignored when bAccumulate is false. */
    Float32 RenderScale  = 1.0F;  /**< Internal accumulation resolution scale, (0, 1]. */
    Float32 Exposure     = 1.0F;  /**< Linear exposure applied by the resolve pass, finite and > 0. */
    Bool bAccumulate     = true;  /**< false = one sample per frame, no temporal averaging. */
    Bool bDenoise        = true;  /**< Filters the lighting spatially, guided by how noisy each pixel still is. */
    Bool bAutoExposure   = false; /**< Exposure scales with the environment light level (multiplies Exposure). */

    /** @return InvalidDesc naming the offending field when a budget leaves its validated range. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;

    friend constexpr Bool operator==( const FPathTracingDesc &, const FPathTracingDesc & ) noexcept = default;
};

/**
 * @struct FRenderEnvironment
 * @brief Session-side environment state pushed by the Runtime environment provider.
 * @details Default is a clear midday sky, so a PathTracing session with no environment call
 *          still renders daylight. Radiometric convention (single, frozen): SunColor is the
 *          perpendicular solar irradiance (already folding Intensity and airmass extinction);
 *          disc radiance = SunColor / sunSolidAngle with sunSolidAngle = 2pi(1 - SunCosAngularRadius);
 *          uniform-cone NEE (pdf = 1/sunSolidAngle) therefore contributes SunColor * cosTheta * BRDF.
 *          CloudWindOffset is provider-integrated metres: non-zero WindSpeed therefore changes
 *          the lighting continuously, which shortens the reusable history (documented behavior). The provider wraps it
 *          modulo a whole number of noise cells at integration time, so Float32 precision survives
 *          arbitrarily long sessions; the wrap shifts the noise by whole cells in one frame (accepted).
 */
struct FRenderEnvironment final
{
    Maths::FVec3f SunDirection  = { 0.0F, 1.0F, 0.0F };
    Maths::FVec3f SunColor      = { 1.0F, 1.0F, 1.0F };
    Float32 SunCosAngularRadius = 0.9999893F; /**< cos(0.265deg): the solar RADIUS, not its diameter. */
    Float32 Turbidity           = 2.0F;
    Float32 CloudCoverage       = 0.4F; /**< 0 clear .. 1 overcast. */
    Float32 CloudDensity        = 1.0F;
    Float32 CloudAltitude       = 1500.0F; /**< Metres. */
    Float32 CloudThickness      = 1200.0F; /**< Metres (slab thickness actually marched). */
    Float32 CloudWindOffset     = 0.0F;    /**< Metres, integrated by the provider. */
    UInt32 CloudSeed            = 0U;
    UInt64 Generation           = 0ULL; /**< Bumped by the provider on every authored change. */

    /** @return InvalidDesc when a value is non-finite, the sun direction is degenerate or a range is violated. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

/**
 * @enum ERenderFrameResult
 * @brief Observable outcome of one consumed frame command.
 */
enum class ERenderFrameResult : UInt8
{
    Idle,
    Enqueued,
    Completed,
    Dropped,
    QueueFull,
    CapacityExceeded,
    InvalidState,
    DeviceLost,
    DeviceClosed,
    RHIError,
    GraphError,
    Presented,
    SwapchainOutOfDate,
    SwapchainSuboptimal,
    ReadbackReady,
    Shutdown,
};

/**
 * @struct FRenderFrameStatus
 * @brief Latest-only, single-reader frame counters and completion result.
 */
struct FRenderFrameStatus
{
    ERenderFrameResult Result                 = ERenderFrameResult::Idle;
    ERenderTechnique Technique                = ERenderTechnique::Raster; /**< Technique in effect on the render thread. */
    UInt64 LastRequestedFrame                 = 0ULL;
    UInt64 LastConsumedFrame                  = 0ULL;
    UInt64 LastConsumedSequence               = 0ULL;
    UInt64 LastSubmittedTimeline              = 0ULL;
    UInt64 LastCompletedTimeline              = 0ULL;
    UInt64 DroppedSnapshotCount               = 0ULL;
    UInt64 RejectedCommandCount               = 0ULL;
    UInt64 PresentCount                       = 0ULL;
    UInt64 DrawCallCount                      = 0ULL; /**< Draws, and dispatches of the path tracer. */
    UInt64 ProxyCount                         = 0ULL;
    UInt64 SnapshotMeshCount                  = 0ULL;
    UInt64 RejectedProxyCount                 = 0ULL;
    Bool bHasActiveCamera                     = false;
    Bool bHasForwardPass                      = false;
    Bool bHasCustomFeature                    = false;
    UInt64 ReadbackByteCount                  = 0ULL;
    UInt64 ExtensionFrameCount                = 0ULL;
    UInt64 RenderedFrameCount                 = 0ULL; /**< Frames submitted to the GPU. */
    UInt64 RenderBusyNanoseconds              = 0ULL; /**< Of the render thread on these frames, without its waits. */
    UInt64 GpuTimedFrameCount                 = 0ULL; /**< Frames whose GPU time was read; stays 0 on a GPU without timestamps. */
    UInt64 GpuBusyNanoseconds                 = 0ULL; /**< Of the GPU on these frames. */
    UInt64 LastPresentIntervalNanoseconds     = 0ULL; /**< Between the last two presented images. */
    UInt64 PreviousPresentIntervalNanoseconds = 0ULL; /**< The one before: up to two images come between two ticks. */
    UInt64 VideoMemoryBytes                   = 0ULL; /**< Buffers and textures this renderer holds on the GPU. */
    UInt64 VideoMemoryTotalBytes              = 0ULL; /**< Memory of the GPU, 0 when its driver does not tell. */
    FRenderExtent3D Extent{};

    friend constexpr auto operator<=>( const FRenderFrameStatus &, const FRenderFrameStatus & ) = default;
};

static_assert( Concepts::CTriviallyCopyable<FRenderExtent3D> );
static_assert( Concepts::CTriviallyCopyable<FRenderFrameRequest> );
static_assert( Concepts::CTriviallyCopyable<FRenderCommand> );
static_assert( Concepts::CTriviallyCopyable<FRenderFrameStatus> );

} // namespace Lumen

#include "Inline/RenderFrameTypes.inl"
