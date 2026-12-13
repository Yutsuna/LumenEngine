/**
 * @file PathTracingSceneExtractor.cpp
 * @brief Implements the extraction of visible proxies into a built path tracing scene.
 */

#include <Renderer/PathTracing/Scene/PathTracingSceneExtractor.hpp>

#include <Algo/Any.hpp>
#include <Core/EnumFlags.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>
#include <String/StringUtils.hpp>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogPathTracingSceneExtractor, "PathTracingSceneResources" );

constexpr Lumen::UInt64 MaxSceneTrianglesCap = 1ULL << 24ULL;

/* */

template <typename TIdentifier>
Lumen::Bool MarkWarnedOnce ( Lumen::TVector<TIdentifier> &InOutWarned, const TIdentifier &InId ) noexcept
{
    const Lumen::Bool bAlreadyWarned = Lumen::Algo::AnyOf( InOutWarned, [&InId] ( const TIdentifier &InExisting ) noexcept
    {
        return InExisting == InId;
    } );
    if ( bAlreadyWarned )
    {
        return false;
    }
    InOutWarned.push_back( InId );
    return true;
}

/* */

Lumen::UInt32 FindOrAppendMaterialSurface ( Lumen::TVector<Lumen::TPair<Lumen::FRenderMaterialId, Lumen::UInt32>> &InOutMap,
                                            Lumen::TVector<Lumen::FSurfaceDesc> &InOutSurfaces,
                                            const Lumen::FRenderMaterialAsset &InMaterial ) noexcept
{
    for ( const auto &Entry : InOutMap )
    {
        if ( Entry.first == InMaterial.Id )
        {
            return Entry.second;
        }
    }

    const Lumen::UInt32 SurfaceIndex = static_cast<Lumen::UInt32>( InOutSurfaces.size() );
    InOutSurfaces.push_back( *InMaterial.Surface );
    InOutMap.emplace_back( InMaterial.Id, SurfaceIndex );
    return SurfaceIndex;
}

/* */

Lumen::UInt32 ComputeMaxTriangles ( const Lumen::UInt64 InMaxBufferBytes ) noexcept
{
    const Lumen::UInt64 MaxTrianglesBound = Lumen::Maths::Max(
        1ULL, InMaxBufferBytes / static_cast<Lumen::UInt64>( sizeof( Lumen::PathTracing::FPTPackedTriangle ) ) );
    return static_cast<Lumen::UInt32>( Lumen::Maths::Min( MaxTrianglesBound, MaxSceneTrianglesCap ) );
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::PathTracing::FPTScene, Lumen::FRendererError> Lumen::PathTracing::FPTSceneExtractor::Extract () noexcept
{
    WarnedMissingGeometries.clear();
    WarnedFallbackMaterials.clear();

    /**
     * INFO: Surface 0 is the default dielectric description: instances whose material carries no surface
     *       description fall back to it, so every appended instance holds a valid surface index.
     */

    Surfaces.push_back( Lumen::FSurfaceDesc{} );

    for ( const Lumen::FRenderProxyEntry &Proxy : Assets.GetEntries() )
    {
        LUMEN_TRY( AppendProxyInstance( Proxy ) );
    }

    const Lumen::PathTracing::FPTBuildOptions Options{ .MaxTriangles = ComputeMaxTriangles( MaxBufferBytes ) };
    LUMEN_EXPECT( BuiltScene, Lumen::PathTracing::FPTSceneBuilder::Build( { Instances.data(), Instances.size() },
                                                                          { Surfaces.data(), Surfaces.size() }, Options ) );
    return BuiltScene;
}

/**
 * Private
 */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneExtractor::AppendProxyInstance ( const Lumen::FRenderProxyEntry &InProxy ) noexcept
{
    /**
     * INFO: A visible proxy without its snapshot transform means the frame and the asset registry disagree
     *       on the same frame: fail the extraction instead of tracing stale geometry. An invisible proxy,
     *       an invisible transform and missing geometry are routine skips, not failures.
     */

    if ( not Lumen::HasAnyFlags( InProxy.Flags, Lumen::ERenderMeshFlags::Visible ) )
    {
        return {};
    }
    const Lumen::TOptional<Lumen::FRenderTransformRecord> Transform = Frame.Snapshot.GetTransform( InProxy.TransformIndex );
    if ( not Transform or Transform->ProxyId != InProxy.ProxyId ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::GraphFailed,
                                       "A visible proxy has no transform in the current snapshot." );
    }
    if ( not Lumen::HasAnyFlags( Transform->Flags, Lumen::ERenderTransformFlags::Visible ) )
    {
        return {};
    }

    const Lumen::FRenderGeometryAsset *Asset = Assets.FindAsset( InProxy.GeometryId );
    if ( Asset == nullptr or Asset->Positions.empty() or Asset->Indices.empty() ) [[unlikely]]
    {
        if ( MarkWarnedOnce( WarnedMissingGeometries, InProxy.GeometryId ) )
        {
            LUMEN_LOG_WARNING( LogPathTracingSceneExtractor,
                               "Visible proxy references missing or unretained geometry {}: skipped by path tracer.",
                               Lumen::ToString( InProxy.GeometryId.GetValue() ) );
        }
        return {};
    }

    const Lumen::UInt32 SurfaceIndex = ResolveSurfaceIndex( InProxy );
    Instances.push_back( Lumen::PathTracing::FPTMeshInstance{
        .GeometryId   = Asset->Id,
        .Positions    = { Asset->Positions.data(), Asset->Positions.size() },
        .Normals      = { Asset->Normals.data(), Asset->Normals.size() },
        .Indices      = { Asset->Indices.data(), Asset->Indices.size() },
        .SurfaceIndex = SurfaceIndex,
        .World        = Transform->WorldTransform,
    } );
    return {};
}

/* */

Lumen::UInt32 Lumen::PathTracing::FPTSceneExtractor::ResolveSurfaceIndex ( const Lumen::FRenderProxyEntry &InProxy ) noexcept
{
    /**
     * INFO: Materials are deduplicated by id into the surface list; a material without a surface description
     *       keeps the default surface 0 and is warned about once per extraction.
     */

    const Lumen::FRenderMaterialAsset *Material = Assets.FindMaterial( InProxy.MaterialId );
    if ( Material != nullptr and Material->Surface.HasValue() )
    {
        return FindOrAppendMaterialSurface( SurfaceIndices, Surfaces, *Material );
    }
    if ( MarkWarnedOnce( WarnedFallbackMaterials, InProxy.MaterialId ) )
    {
        LUMEN_LOG_WARNING( LogPathTracingSceneExtractor,
                           "Visible proxy material {} has no surface description; default dielectric surface used.",
                           Lumen::ToString( InProxy.MaterialId.GetValue() ) );
    }
    return 0U;
}
