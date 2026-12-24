/**
 * @file SurfaceGuide.glsl
 * @brief Surface a pixel shows, in 32 bits: what decides which pixels may share their lighting.
 */

#ifndef LUMEN_PT_STORAGE_SURFACE_GUIDE_GLSL
#define LUMEN_PT_STORAGE_SURFACE_GUIDE_GLSL

#include <Lumen/Geometry/Octahedral.glsl>

/** Guide of a pixel showing the sky: no surface is stored with this value. */
const uint SurfaceGuideSky = 0u;
/** Range of the stored depth, inside that of a positive half float. */
const float SurfaceGuideMinDepth = 1.0e-4;
const float SurfaceGuideMaxDepth = 65000.0;
/** Largest magnitude and zero of a stored component of the octahedral normal. */
const float SurfaceGuideNormalScale = 127.0;
const float SurfaceGuideNormalZero  = 128.0;

/** Bit left free by the depth, which is positive: tells apart the faces of a mirror (FPrimarySurface.bOtherFace). */
const uint SurfaceGuideOtherFace = 0x80000000u;

/**
 * @brief Packs a surface: 8 + 8 bits of octahedral normal and a half float of depth along the camera axis.
 * @param InDepth Depth along the camera axis, not distance: a point is then the camera plus the depth times a
 *        direction linear in the pixel position (CameraDepthDirection), which needs no square root to rebuild.
 */
uint PackSurfaceGuide ( const vec3 InNormal, const float InDepth )
{
    const vec2 Encoded = OctahedralEncode( InNormal ) * SurfaceGuideNormalScale + ( SurfaceGuideNormalZero + 0.5 );
    const uvec2 Normal = uvec2( clamp( Encoded, 1.0, 255.0 ) );
    const uint Depth   = packHalf2x16( vec2( clamp( InDepth, SurfaceGuideMinDepth, SurfaceGuideMaxDepth ), 0.0 ) );
    return Normal.x | ( Normal.y << 8u ) | ( Depth << 16u );
}

/* */

/**
 * @brief Depth along the camera axis; 0 for the sky.
 */
float SurfaceGuideDepth ( const uint InGuide )
{
    return abs( unpackHalf2x16( InGuide ).y );
}

/* */

/**
 * @brief Stored octahedral components of the normal, in bytes 0 and 1 of the guide (not yet centred on zero).
 */
ivec2 SurfaceGuideNormalBytes ( const uint InGuide )
{
    return ivec2( InGuide & 0xFFu, ( InGuide >> 8u ) & 0xFFu );
}

/* */

/**
 * @brief Unit normal of the surface.
 */
vec3 SurfaceGuideNormal ( const uint InGuide )
{
    const vec2 Encoded = vec2( SurfaceGuideNormalBytes( InGuide ) ) - SurfaceGuideNormalZero;
    return OctahedralDecode( Encoded / SurfaceGuideNormalScale );
}

#endif // LUMEN_PT_STORAGE_SURFACE_GUIDE_GLSL
