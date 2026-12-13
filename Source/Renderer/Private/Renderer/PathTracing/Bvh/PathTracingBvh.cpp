/**
 * @file PathTracingBvh.cpp
 * @brief Implements the scene builder facade: surface packing, build validation and pipeline orchestration.
 */

#include <Renderer/PathTracing/Bvh/PathTracingBvh.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhEmissiveExtractor.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhFlattener.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhKeys.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhNormalDeduplicator.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhSah.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhTreeBuilder.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhTriangle.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

Lumen::PathTracing::FPTPackedSurface PackSurface ( const Lumen::FSurfaceDesc &InSurface ) noexcept
{
    return Lumen::PathTracing::FPTPackedSurface{
        .BaseColor        = InSurface.BaseColor,
        .Metallic         = InSurface.Metallic,
        .Emission         = InSurface.Emission,
        .EmissionStrength = InSurface.EmissionStrength,
        .Roughness        = InSurface.Roughness,
        .Transmission     = InSurface.Metallic > 0.0F ? 0.0F : InSurface.Transmission,
        .Ior              = InSurface.IOR,
        .Clearcoat        = InSurface.Clearcoat,
    };
}

/* */

void PackSurfaces ( Lumen::TSpan<const Lumen::FSurfaceDesc> InSurfaces,
                    Lumen::TVector<Lumen::PathTracing::FPTPackedSurface> &OutSurfaces ) noexcept
{
    if ( InSurfaces.empty() )
    {
        OutSurfaces.push_back( PackSurface( Lumen::FSurfaceDesc{} ) );
        return;
    }

    OutSurfaces.reserve( InSurfaces.size() );
    for ( const Lumen::FSurfaceDesc &Surface : InSurfaces )
    {
        OutSurfaces.push_back( PackSurface( Surface ) );
    }
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTBuildOptions::Validate () const noexcept
{
    if ( MaxTriangles == 0U or MaxDepth == 0U or MaxDepth > MaxBvhDepth or LeafTriangleCount == 0U ) [[unlikely]]
    {
        FString Message =
            std::format( "BVH build options require non-zero capacity and leaf count, and depth in [1, {}].", MaxBvhDepth );
        return RendererFailure( ERendererError::InvalidDesc, std::move( Message ) );
    }
    return {};
}

/* */

Lumen::TExpected<Lumen::PathTracing::FPTScene, Lumen::FRendererError> Lumen::PathTracing::FPTSceneBuilder::Build (
    TSpan<const FPTMeshInstance> InMeshes, TSpan<const FSurfaceDesc> InSurfaces, const FPTBuildOptions &InOptions ) noexcept
{
    LUMEN_TRY( InOptions.Validate() );

    FPTScene Scene;
    PackSurfaces( InSurfaces, Scene.Surfaces );

    /**
     * INFO: Surfaces are packed first so their count is the authority the flattener validates mesh
     *       surface indices against. Flattening then validates every mesh and the triangle capacity
     *       before appending a single world-space triangle; degenerate or non-finite triangles are
     *       only counted as filtered, never emitted.
     */

    TVector<FPTBvhTriangle> Work;
    FPTBvhFlattener Flattener = { InMeshes, Scene.Surfaces.size(), InOptions.MaxTriangles, Work, Scene.FilteredTriangleCount };
    LUMEN_TRY( Flattener.Flatten() );

    /**
     * INFO: Deduplicate right after flattening, while the work list is still in source order: corners
     *       sharing their exact (position bits, normal bits) key collapse into one packed normal, and
     *       each triangle's NormalKeys are rewritten in place for the tree builder.
     */

    FPTBvhNormalDeduplicator Deduplicator = { Work, Scene.Normals };
    Deduplicator.Deduplicate();

    /**
     * INFO: An empty work list is a valid empty scene, not an error: every source triangle was filtered
     *       out, so return the surfaces and counters filled so far instead of building a tree over
     *       zero triangles.
     */

    if ( Work.empty() )
    {
        return Scene;
    }

    /**
     * INFO: The tree builder owns the order permutation and emits nodes depth-first; SourceToOutput,
     *       filled as leaves pack their triangles, is the bridge the emissive stage needs between a
     *       source-order work triangle and its final packed position.
     */

    TVector<UInt32> SourceToOutput;
    FPTBvhTreeBuilder TreeBuilder = { TSpan<const FPTBvhTriangle>{ Work.data(), Work.size() }, InOptions, Scene, SourceToOutput };

    LUMEN_TRY( TreeBuilder.Build() );

    /**
     * INFO: Emissives come last because they need the finished source-to-output mapping: sampling
     *       probabilities are proportional to emitted power (area times emitted luminance), and the
     *       returned total is the normalization the shaders evaluate sampling densities against.
     */

    FPTBvhEmissiveExtractor Extractor = { { Work.data(), Work.size() },
                                          { SourceToOutput.data(), SourceToOutput.size() },
                                          { Scene.Surfaces.data(), Scene.Surfaces.size() },
                                          Scene.Emissives };
    Scene.EmissivePower               = Extractor.Extract();
    return Scene;
}
