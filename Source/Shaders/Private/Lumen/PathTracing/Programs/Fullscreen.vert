/**
 * @file Fullscreen.vert
 * @brief Fullscreen triangle for the accumulation and resolve stages.
 * @details Positions come from gl_VertexID: draw 3 vertices, bind no vertex buffer.
 */

#version 460 core

void main ()
{
    const vec2 Corner = vec2( float( ( gl_VertexID << 1 ) & 2 ), float( gl_VertexID & 2 ) );
    gl_Position       = vec4( Corner * 2.0 - 1.0, 0.0, 1.0 );
}
