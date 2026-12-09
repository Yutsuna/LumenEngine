/**
 * @file RenderSnapshotView.inl
 * @brief Inline implementation of snapshot query helpers.
 */

#pragma once

#include <Algo/ForEach.hpp>
#include <Core/CoreDefinitions.hpp>

#include <Rendering/RenderSnapshotView.hpp>

/**
 * Public
 */

inline const Lumen::FRenderCameraRecord *Lumen::FRenderSnapshotView::FindActiveCamera () const noexcept
{
    const FRenderCameraRecord *Camera = nullptr;

    /**
     * INFO: The lowest-ID active camera wins, so this is a minimum scan over an accumulated
     *       candidate rather than a first match: a hand-built view is not required to be sorted.
     */

    for ( const FRenderCameraRecord &Candidate : Cameras )
    {
        if ( not HasAnyFlags( Candidate.Flags, ERenderCameraFlags::Active ) )
        {
            continue;
        }
        if ( Camera == nullptr or Candidate.ProxyId < Camera->ProxyId )
        {
            Camera = &Candidate;
        }
    }
    return Camera;
}

/* */

inline const Lumen::FRenderMeshRecord *
Lumen::FRenderSnapshotView::FindMesh ( const FRenderGeometryId InGeometryId ) const noexcept
{
    return Algo::ForEachUntil( Meshes, [InGeometryId] ( const FRenderMeshRecord &InCandidate ) noexcept -> Bool
    {
        return InCandidate.GeometryId == InGeometryId and HasAnyFlags( InCandidate.Flags, ERenderMeshFlags::Visible );
    } );
}

/* */

inline Lumen::TOptional<Lumen::FRenderTransformRecord>
Lumen::FRenderSnapshotView::GetTransform ( const USize InIndex ) const noexcept
{
    if ( InIndex >= Transforms.size() )
    {
        return {};
    }
    return TOptional<FRenderTransformRecord>( Transforms[InIndex] );
}

/* */

inline Lumen::Maths::FMat4x4f Lumen::FRenderSnapshotView::ComputeMvp ( const FRenderCameraRecord &InCamera,
                                                                       const FRenderMeshRecord &InMesh ) const noexcept
{
    LUMEN_ASSERT( InMesh.TransformIndex < Transforms.size() );
    LUMEN_ASSERT( Transforms.at( InMesh.TransformIndex ).ProxyId == InMesh.ProxyId );
    return InCamera.Projection * InCamera.View * Transforms[InMesh.TransformIndex].WorldTransform;
}
