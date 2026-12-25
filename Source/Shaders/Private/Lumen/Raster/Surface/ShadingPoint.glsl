/**
 * @file ShadingPoint.glsl
 * @brief What the pixel stages of the raster surfaces receive from Surface.vert, and the shading point they make of it.
 *        Reads Frame.Camera.
 */

#ifndef LUMEN_RASTER_SHADING_POINT_GLSL
#define LUMEN_RASTER_SHADING_POINT_GLSL

#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/HitPoint.glsl>

layout( location = 0 ) in vec3 InWorldPosition;
layout( location = 1 ) in vec3 InWorldNormal;

/**
 * @brief Direction from the point shaded to the camera.
 */
vec3 RasterViewDirection ()
{
    return normalize( Frame.Camera.Position - InWorldPosition );
}

/* */

/**
 * @brief Point shaded and its normals, turned toward InView: the face drawn, and the interpolated normal where it faces
 *        the viewer.
 */
FHitPoint RasterShadingPoint ( const vec3 InView )
{
    vec3 GeometricNormal = SafeNormalize( cross( dFdx( InWorldPosition ), dFdy( InWorldPosition ) ), InView );
    GeometricNormal      = dot( GeometricNormal, InView ) < 0.0 ? -GeometricNormal : GeometricNormal;
    vec3 Normal          = SafeNormalize( InWorldNormal, GeometricNormal );
    Normal               = dot( Normal, GeometricNormal ) < 0.0 ? -Normal : Normal;
    Normal               = dot( Normal, InView ) <= 0.0 ? GeometricNormal : Normal;
    return FHitPoint( InWorldPosition, GeometricNormal, Normal, 0u, gl_FrontFacing );
}

#endif // LUMEN_RASTER_SHADING_POINT_GLSL
