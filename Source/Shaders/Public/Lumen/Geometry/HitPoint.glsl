/**
 * @file HitPoint.glsl
 * @brief Point of a surface being shaded, however it was reached: by a ray or by the rasterizer.
 */

#ifndef LUMEN_GEOMETRY_HIT_POINT_GLSL
#define LUMEN_GEOMETRY_HIT_POINT_GLSL

/**
 * @struct FHitPoint
 * @brief Shading point. Both normals are oriented toward the side it is seen from.
 */
struct FHitPoint
{
    vec3 Position;        /**< World-space position of the point. */
    vec3 GeometricNormal; /**< Decides sidedness and ray offsets. */
    vec3 ShadingNormal;   /**< Interpolated, smooth shading normal, drives the BSDF. */
    uint SurfaceIndex;    /**< Index of the surface, for programs that keep them in a table. */
    bool bFrontFace;      /**< Whether that orientation was already the outward one. */
};

#endif // LUMEN_GEOMETRY_HIT_POINT_GLSL
