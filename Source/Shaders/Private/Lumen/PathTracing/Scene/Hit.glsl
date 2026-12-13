/**
 * @file Hit.glsl
 * @brief Ray hit records: the raw traversal result and the resolved shading point.
 */

#ifndef LUMEN_PT_SCENE_HIT_GLSL
#define LUMEN_PT_SCENE_HIT_GLSL

#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Ray.glsl>

/**
 * Smallest cosine, against the geometric normal, that the mirror of the incoming ray about the shading normal
 * may have. Below it the interpolated normal would scatter the ray to the wrong side of the triangle.
 */
const float HitMinShadingCosine = 0.01;

/**
 * @struct FHit
 * @brief Raw traversal result: what was hit, not yet what it looks like.
 */
struct FHit
{
    float Distance;
    uint TriangleIndex;
    vec2 Barycentric;
    bool bFound;
};

/**
 * @struct FHitPoint
 * @brief Shading point. Both normals are oriented against the incoming ray.
 */
struct FHitPoint
{
    vec3 Position;        /**< World-space position of the hit point. */
    vec3 GeometricNormal; /**< Decides sidedness and ray offsets. */
    vec3 ShadingNormal;   /**< Interpolated, smooth shading normal, drives the BSDF. */
    uint SurfaceIndex;    /**< Index of the surface that was hit. */
    bool bFrontFace;      /**< Wether that orientation was already the outward one. */
};

/* */

/**
 * @brief Returns a no-hit result with the given distance.
 * @param InDistance The distance to the no-hit point.
 * @return A no-hit result with the given distance.
 */
FHit MakeNoHit ( const float InDistance )
{
    FHit Hit;
    Hit.Distance      = InDistance;
    Hit.TriangleIndex = 0u;
    Hit.Barycentric   = vec2( 0.0 );
    Hit.bFound        = false;
    return Hit;
}

/* */

/**
 * @brief Resolves a hit point from the given ray and hit information.
 *
 * @param InRay The ray that hit the scene.
 * @param InHit The hit information.
 * @return The resolved hit point.
 */
FHitPoint ResolveHitPoint ( const FRay InRay, const FHit InHit )
{
    const FPackedTriangle Triangle = LoadTriangle( InHit.TriangleIndex );

    const vec3 Edge1            = Triangle.Vertex1 - Triangle.Vertex0;
    const vec3 Edge2            = Triangle.Vertex2 - Triangle.Vertex0;
    const vec3 OutwardGeometric = SafeNormalize( cross( Edge1, Edge2 ), -InRay.Direction );

    const uint NormalBase     = InHit.TriangleIndex * 3u;
    const vec3 Normal0        = LoadNormal( LoadNormalIndex( NormalBase ) ).Normal;
    const vec3 Normal1        = LoadNormal( LoadNormalIndex( NormalBase + 1u ) ).Normal;
    const vec3 Normal2        = LoadNormal( LoadNormalIndex( NormalBase + 2u ) ).Normal;
    const float Weight0       = 1.0 - InHit.Barycentric.x - InHit.Barycentric.y;
    const vec3 Interpolated   = Normal0 * Weight0 + Normal1 * InHit.Barycentric.x + Normal2 * InHit.Barycentric.y;
    const vec3 OutwardShading = SafeNormalize( Interpolated, OutwardGeometric );

    const bool bFrontFace = dot( OutwardGeometric, InRay.Direction ) < 0.0;

    FHitPoint Point;
    Point.Position        = InRay.Origin + InRay.Direction * InHit.Distance;
    Point.GeometricNormal = bFrontFace ? OutwardGeometric : -OutwardGeometric;
    Point.ShadingNormal   = bFrontFace ? OutwardShading : -OutwardShading;
    Point.SurfaceIndex    = Triangle.SurfaceIndex;
    Point.bFrontFace      = bFrontFace;

    /**
     * INFO: At grazing incidence on a curved, tessellated surface the interpolated normal can face away
     *       from the viewer or mirror the ray below the triangle: every lobe would then sample an invalid
     *       direction and the silhouette would turn black. The geometric normal is used there instead.
     */
    const vec3 Reflected = reflect( InRay.Direction, Point.ShadingNormal );
    if ( dot( Point.ShadingNormal, -InRay.Direction ) < HitMinShadingCosine ||
         dot( Reflected, Point.GeometricNormal ) < HitMinShadingCosine )
    {
        Point.ShadingNormal = Point.GeometricNormal;
    }
    return Point;
}

/* */

/**
 * @brief Origin of a ray leaving InPoint along InDirection, pushed off the surface to the side the ray goes to.
 */
vec3 OffsetRayOrigin ( const FHitPoint InPoint, const vec3 InDirection )
{
    const float Side = dot( InDirection, InPoint.GeometricNormal ) >= 0.0 ? 1.0 : -1.0;
    return InPoint.Position + InPoint.GeometricNormal * ( Side * Frame.Integrator.RayEpsilon );
}

#endif // LUMEN_PT_SCENE_HIT_GLSL
