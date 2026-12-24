/**
 * @file Surface.glsl
 * @brief Surfaces of the traced scene, read from its storage buffer.
 */

#ifndef LUMEN_PT_SCENE_SURFACE_GLSL
#define LUMEN_PT_SCENE_SURFACE_GLSL

#include <Lumen/Material/Surface.glsl>

/**
 * @brief Loads a surface from the packed surface buffer.
 */
FSurface LoadSurface ( const uint InIndex )
{
    return UnpackSurface( LoadPackedSurface( InIndex ) );
}

#endif // LUMEN_PT_SCENE_SURFACE_GLSL
