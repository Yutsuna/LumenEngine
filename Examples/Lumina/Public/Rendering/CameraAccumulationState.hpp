/**
 * @file CameraAccumulationState.hpp
 * @brief Camera-derived constants and accumulation state of the Lumina path tracer.
 */

#pragma once

#include <Execution/RenderFeature.hpp>
#include <Maths/Vec.hpp>
#include <Rendering/RenderSnapshotView.hpp>

namespace Lumen
{

/**
 * @struct FPathTraceConstants
 * @brief Inline constants consumed by the path-tracing fragment shader.
 */
struct alignas( 16 ) FPathTraceConstants
{
    Maths::FVec4f ResolutionFrame;
    Maths::FVec4f CameraPosition;
    Maths::FVec4f CameraForward;
    Maths::FVec4f CameraRight;
    Maths::FVec4f CameraUp;
    Maths::FVec4f CameraParams;
};

/**
 * @struct FPostProcessConstants
 * @brief Inline constants consumed by the bloom and display fragment shaders.
 */
struct alignas( 16 ) FPostProcessConstants
{
    Maths::FVec4f Values;
};

static_assert( sizeof( FPathTraceConstants ) == 96U );
static_assert( sizeof( FPostProcessConstants ) == 16U );

/**
 * @struct FCameraBasis
 * @brief Orthonormal camera basis and projection scale extracted from a snapshot.
 */
struct FCameraBasis
{
    Maths::FVec3f Position;
    Maths::FVec3f Forward;
    Maths::FVec3f Up;
    Maths::FVec3f Right;
    Float32 TanHalfFov = 1.0F;
};

/**
 * @class FCameraAccumulationState
 * @brief Detects camera changes and owns the ping-pong sample counter.
 */
class FCameraAccumulationState final
{
public:

    /**
     * @brief Extracts the active camera and restarts accumulation when it moved.
     * @param InSnapshot Render snapshot of the current frame.
     */
    [[nodiscard]] FRenderExtensionExpected ApplyCamera ( const FRenderSnapshotView &InSnapshot ) noexcept;

    /**
     * @brief Restarts accumulation without changing the observed camera.
     */
    void Reset () noexcept;

    /**
     * @brief Advances the ping-pong index and the sample counter after a committed frame.
     */
    void Commit () noexcept;

    [[nodiscard]] UInt64 GetSampleCount () const noexcept;
    [[nodiscard]] UInt32 GetReadIndex () const noexcept;
    [[nodiscard]] UInt32 GetWriteIndex () const noexcept;
    [[nodiscard]] const FCameraBasis &GetCamera () const noexcept;

    [[nodiscard]] FPathTraceConstants MakePathConstants ( const FRenderExtent3D &InExtent ) const noexcept;
    [[nodiscard]] FPostProcessConstants MakeNextSampleConstants () const noexcept;

private:

    FCameraBasis Camera;
    Maths::FVec3f LastCameraPosition;
    Maths::FVec3f LastCameraForward;
    Float32 LastTanHalfFov = 0.0F;
    UInt64 SampleCount     = 0ULL;
    UInt32 PingPong        = 0U;
    Bool bHasCamera        = false;
};

} // namespace Lumen
