/**
 * @file Triangle.glsl
 * @brief Ray versus triangle.
 */

#ifndef LUMEN_GEOMETRY_TRIANGLE_GLSL
#define LUMEN_GEOMETRY_TRIANGLE_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Geometry/Ray.glsl>

/**
 * @brief Moller-Trumbore intersection.
 * @details Two-sided, restricted to the open interval ( TMin, TMax ) of the ray.
 *
 * @param InRay Ray to intersect with the triangle.
 * @param InVertex0 First triangle vertex.
 * @param InVertex1 Second triangle vertex.
 * @param InVertex2 Third triangle vertex.
 * @param OutDistance Distance from the ray origin to the intersection point.
 * @param OutBarycentric Weights of Vertex1 (x) and Vertex2 (y); the weight of Vertex0 is 1 - x - y.
 *
 * @return false for a miss, for a parallel ray and for a degenerate triangle (|determinant| < LUMEN_NEARLY_ZERO).
 */
bool RayIntersectsTriangle ( const FRay InRay,
                             const vec3 InVertex0,
                             const vec3 InVertex1,
                             const vec3 InVertex2,
                             out float OutDistance,
                             out vec2 OutBarycentric )
{
    OutDistance    = InRay.TMax;
    OutBarycentric = vec2( 0.0 );

    const vec3 Edge01               = InVertex1 - InVertex0;
    const vec3 Edge02               = InVertex2 - InVertex0;
    const vec3 DirectionCrossEdge02 = cross( InRay.Direction, Edge02 );
    const float Determinant         = dot( Edge01, DirectionCrossEdge02 );

    if ( abs( Determinant ) < LUMEN_NEARLY_ZERO )
    {
        return false;
    }

    const float InverseDeterminant = 1.0 / Determinant;
    const vec3 VertexToOrigin      = InRay.Origin - InVertex0;
    const float Weight1            = dot( VertexToOrigin, DirectionCrossEdge02 ) * InverseDeterminant;

    if ( Weight1 < 0.0 || Weight1 > 1.0 )
    {
        return false;
    }

    const vec3 OriginCrossEdge01 = cross( VertexToOrigin, Edge01 );
    const float Weight2          = dot( InRay.Direction, OriginCrossEdge01 ) * InverseDeterminant;

    if ( Weight2 < 0.0 || Weight1 + Weight2 > 1.0 )
    {
        return false;
    }

    const float Distance = dot( Edge02, OriginCrossEdge01 ) * InverseDeterminant;
    if ( Distance <= InRay.TMin || Distance >= InRay.TMax )
    {
        return false;
    }

    OutDistance    = Distance;
    OutBarycentric = vec2( Weight1, Weight2 );
    return true;
}

#endif // LUMEN_GEOMETRY_TRIANGLE_GLSL
