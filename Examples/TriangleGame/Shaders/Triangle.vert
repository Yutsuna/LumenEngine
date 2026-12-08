/**
 * @file Triangle.vert
 * @brief Vertex shader for the triangle game.
 */

 #version 460 core

 layout( std140, binding = 0 ) uniform UniformBlock0
 {
     mat4 View;
     mat4 Projection;
     mat4 World;
 } Constants;

 layout( location = 0 ) in vec3 InPosition;
 layout( location = 1 ) in vec3 InColor;
 layout( location = 0 ) out vec3 Color;

 void main ()
 {
     gl_Position = Constants.Projection * Constants.View * Constants.World * vec4( InPosition, 1.0 );
     Color       = InColor;
 }
