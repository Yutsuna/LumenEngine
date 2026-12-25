/**
 * @file FullscreenTriangle.glsl
 * @brief One triangle covering the target, built from gl_VertexID: draw 3 vertices, bind no vertex buffer.
 */

#ifndef LUMEN_GEOMETRY_FULLSCREEN_TRIANGLE_GLSL
#define LUMEN_GEOMETRY_FULLSCREEN_TRIANGLE_GLSL

/**
 * @brief Clip space position of a vertex of the triangle.
 * @param InVertex Vertex of the draw, 0 to 2.
 */
vec4 FullscreenTrianglePosition ( const int InVertex )
{
    const vec2 Corner = vec2( float( ( InVertex << 1 ) & 2 ), float( InVertex & 2 ) );
    return vec4( Corner * 2.0 - 1.0, 0.0, 1.0 );
}

#endif // LUMEN_GEOMETRY_FULLSCREEN_TRIANGLE_GLSL
