/**
 * @file PathTracingSceneChangeTracker.cpp
 * @brief Implements the scene change comparison gating path tracing BVH rebuilds.
 */

#include <Renderer/PathTracing/Scene/PathTracingSceneChangeTracker.hpp>

/**
 * Public
 */

Lumen::Bool
Lumen::PathTracing::FPTSceneChangeTracker::Update ( const Lumen::TSpan<const Lumen::FRenderMeshRecord> InMeshes,
                                                    const Lumen::TSpan<const Lumen::FRenderTransformRecord> InTransforms,
                                                    const Lumen::UInt64 InAssetRevision ) noexcept
{
    Lumen::Bool bChanged = not bHasScene or CachedAssetRevision != InAssetRevision or CachedMeshes.size() != InMeshes.size();

    for ( Lumen::USize Index = 0ULL; not bChanged and Index < InMeshes.size(); ++Index )
    {
        const Lumen::USize TransformIndex = InMeshes[Index].TransformIndex;
        const Lumen::Bool bMeshEq         = CachedMeshes[Index].Equals( InMeshes[Index] );
        const Lumen::Bool bTransformEq =
            TransformIndex < InTransforms.size() and CachedMeshTransforms[Index].Equals( InTransforms[TransformIndex] );

        bChanged = not bMeshEq or not bTransformEq;
    }

    if ( not bChanged )
    {
        return false;
    }

    CachedMeshes.assign( InMeshes.begin(), InMeshes.end() );
    CachedMeshTransforms.clear();
    CachedMeshTransforms.reserve( InMeshes.size() );

    for ( const Lumen::FRenderMeshRecord &Mesh : InMeshes )
    {

        /**
         * INFO: A mesh addressing no transform is cached with an empty record: the rebuild rejects it, and the
         *       next call compares it as changed until the snapshot is repaired.
         */
        CachedMeshTransforms.push_back( Mesh.TransformIndex < InTransforms.size() ? InTransforms[Mesh.TransformIndex]
                                                                                  : Lumen::FRenderTransformRecord{} );
    }
    CachedAssetRevision = InAssetRevision;
    bHasScene           = true;
    return true;
}
