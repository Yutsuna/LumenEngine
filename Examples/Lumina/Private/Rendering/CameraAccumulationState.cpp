/**
 * @file CameraAccumulationState.cpp
 * @brief Implements camera extraction and accumulation reset detection.
 */

#include <LuminaError.hpp>

#include <Rendering/CameraAccumulationState.hpp>

#include <Maths/Macros.hpp>

/**
 * Private
 */

namespace
{

/**
 * @brief Finds the active camera with the lowest proxy identifier.
 * @param InSnapshot Render snapshot to inspect.
 * @return Pointer to the selected camera record, or nullptr when none is active.
 */
const Lumen::FRenderCameraRecord *FindActiveCamera ( const Lumen::FRenderSnapshotView &InSnapshot ) noexcept
{
    const Lumen::FRenderCameraRecord *Active = nullptr;
    for ( const Lumen::FRenderCameraRecord &Camera : InSnapshot.Cameras )
    {
        if ( Lumen::HasAnyFlags( Camera.Flags, Lumen::ERenderCameraFlags::Active ) and
             ( Active == nullptr or Camera.ProxyId < Active->ProxyId ) )
        {
            Active = &Camera;
        }
    }
    return Active;
}

/**
 * @brief Finds the transform record matching a camera proxy.
 * @param InSnapshot Render snapshot to inspect.
 * @param InProxyId Camera proxy identifier.
 * @return Pointer to the matching transform, or nullptr when absent.
 */
const Lumen::FRenderTransformRecord *FindCameraTransform ( const Lumen::FRenderSnapshotView &InSnapshot,
                                                           const Lumen::FRenderProxyId &InProxyId ) noexcept
{
    for ( const Lumen::FRenderTransformRecord &Transform : InSnapshot.Transforms )
    {
        if ( Transform.ProxyId == InProxyId )
        {
            return &Transform;
        }
    }
    return nullptr;
}

} // namespace

/**
 * Public
 */

Lumen::FRenderExtensionExpected Lumen::FCameraAccumulationState::ApplyCamera ( const FRenderSnapshotView &InSnapshot ) noexcept
{
    const FRenderCameraRecord *const ActiveCamera = FindActiveCamera( InSnapshot );
    if ( ActiveCamera == nullptr )
    {
        return MakeUnexpected( MakeRenderError( "The Lumina snapshot has no active camera." ) );
    }
    const FRenderTransformRecord *const CameraTransform = FindCameraTransform( InSnapshot, ActiveCamera->ProxyId );
    if ( CameraTransform == nullptr )
    {
        return MakeUnexpected( MakeRenderError( "The active Lumina camera has no transform." ) );
    }

    const Maths::FMat4x4f &WorldTransform = CameraTransform->WorldTransform;
    Camera.Position                       = Maths::FVec3f( WorldTransform[3].X, WorldTransform[3].Y, WorldTransform[3].Z );

    /** INFO: The shader basis is left-handed, so Right is the negation of the LookAt rig's column 0. */
    Camera.Forward = Maths::FVec3f( WorldTransform[2].X, WorldTransform[2].Y, WorldTransform[2].Z );
    Camera.Up      = Maths::FVec3f( WorldTransform[1].X, WorldTransform[1].Y, WorldTransform[1].Z );
    Camera.Right   = Maths::FVec3f( -WorldTransform[0].X, -WorldTransform[0].Y, -WorldTransform[0].Z );

    /** INFO: Perspective stores +/- 1 / tan(fov / 2) in [1][1]; only the magnitude is needed. */
    const Float32 ProjectionScale = ActiveCamera->Projection[1].Data[1];
    Camera.TanHalfFov             = ProjectionScale != 0.0F ? 1.0F / Maths::Abs( ProjectionScale ) : 1.0F;

    /** INFO: A rotation-only look-at or a FOV change restarts accumulation exactly like a translation. */
    if ( not bHasCamera or Camera.Position != LastCameraPosition or Camera.Forward != LastCameraForward or
         Camera.TanHalfFov != LastTanHalfFov )
    {
        Reset();
    }
    bHasCamera         = true;
    LastCameraPosition = Camera.Position;
    LastCameraForward  = Camera.Forward;
    LastTanHalfFov     = Camera.TanHalfFov;
    return {};
}

void Lumen::FCameraAccumulationState::Reset () noexcept
{
    SampleCount = 0ULL;
    PingPong    = 0U;
}

void Lumen::FCameraAccumulationState::Commit () noexcept
{
    PingPong = 1U - PingPong;
    ++SampleCount;
}

Lumen::UInt64 Lumen::FCameraAccumulationState::GetSampleCount () const noexcept
{
    return SampleCount;
}

Lumen::UInt32 Lumen::FCameraAccumulationState::GetReadIndex () const noexcept
{
    return PingPong;
}

Lumen::UInt32 Lumen::FCameraAccumulationState::GetWriteIndex () const noexcept
{
    return 1U - PingPong;
}

const Lumen::FCameraBasis &Lumen::FCameraAccumulationState::GetCamera () const noexcept
{
    return Camera;
}

Lumen::FPathTraceConstants Lumen::FCameraAccumulationState::MakePathConstants ( const FRenderExtent3D &InExtent ) const noexcept
{
    return {
        .ResolutionFrame = Maths::FVec4f( static_cast<Float32>( InExtent.Width ), static_cast<Float32>( InExtent.Height ),
                                          static_cast<Float32>( SampleCount ), 0.0F ),
        .CameraPosition  = Maths::FVec4f( Camera.Position.X, Camera.Position.Y, Camera.Position.Z, 0.0F ),
        .CameraForward   = Maths::FVec4f( Camera.Forward.X, Camera.Forward.Y, Camera.Forward.Z, 0.0F ),
        .CameraRight     = Maths::FVec4f( Camera.Right.X, Camera.Right.Y, Camera.Right.Z, 0.0F ),
        .CameraUp        = Maths::FVec4f( Camera.Up.X, Camera.Up.Y, Camera.Up.Z, 0.0F ),
        .CameraParams    = Maths::FVec4f( Camera.TanHalfFov, 0.0F, 0.0F, 0.0F ),
    };
}

Lumen::FPostProcessConstants Lumen::FCameraAccumulationState::MakeNextSampleConstants () const noexcept
{
    return { .Values = Maths::FVec4f( static_cast<Float32>( SampleCount + 1ULL ), 0.0F, 0.0F, 0.0F ) };
}
