/**
 * @file RadianceWeight.glsl
 * @brief Averaging linear radiance as the eye will see it: a very bright value must not outweigh all its neighbours.
 */

#ifndef LUMEN_RASTER_RADIANCE_WEIGHT_GLSL
#define LUMEN_RASTER_RADIANCE_WEIGHT_GLSL

#include <Lumen/Color/Luminance.glsl>

/** NOTE: Include Lumen/Raster/Layout/FrameParams.glsl first: it states the largest radiance. */

/** @brief Radiance brought below a luminance of one, by the weight 1 / (1 + luminance). */
vec3 CompressRadiance ( const vec3 InRadiance )
{
    return InRadiance / ( 1.0 + Luminance( InRadiance ) );
}

/** @brief Radiance of a compressed colour, such as a mean of compressed colours. */
vec3 ExpandRadiance ( const vec3 InColor )
{
    /**
     * INFO: What a radiance of RasterMaxRadiance leaves of one: nothing brighter was compressed.
     */
    return InColor / max( 1.0 - Luminance( InColor ), 1.0 / ( 1.0 + RasterMaxRadiance ) );
}

#endif // LUMEN_RASTER_RADIANCE_WEIGHT_GLSL
