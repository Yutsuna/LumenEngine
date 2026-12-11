/**
 * @file Fresnel.glsl
 * @brief Fresnel reflectance for conductors and dielectrics.
 */

#ifndef LUMEN_PT_MATERIAL_FRESNEL_GLSL
#define LUMEN_PT_MATERIAL_FRESNEL_GLSL

#include <Lumen/Core/Math.glsl>

/**
 * @brief Schlick approximation, used for conductors where InNormalIncidence is the base colour.
 */
vec3 FresnelSchlick ( const float InCosine, const vec3 InNormalIncidence )
{
    return InNormalIncidence + ( vec3( 1.0 ) - InNormalIncidence ) * Pow5( Saturate( 1.0 - InCosine ) );
}

/* */

/**
 * @brief Exact unpolarized Fresnel reflectance of a dielectric interface.

 * @param InCosIncident Cosine between the normal and the incident direction, on the incident side.
 * @param InRelativeIor Index of the transmitting medium divided by the index of the incident medium.
 *        Entering glass from air is Ior, leaving it is 1 / Ior. Returns 1 under total internal reflection.
 *
 * @return Fresnel reflectance.
 */
float FresnelDielectric ( const float InCosIncident, const float InRelativeIor )
{
    const float CosIncident           = Saturate( InCosIncident );
    const float SinTransmittedSquared = ( 1.0 - Square( CosIncident ) ) / Square( InRelativeIor );
    if ( SinTransmittedSquared >= 1.0 )
    {
        return 1.0;
    }

    const float CosTransmitted = sqrt( 1.0 - SinTransmittedSquared );
    const float Parallel = ( InRelativeIor * CosIncident - CosTransmitted ) / ( InRelativeIor * CosIncident + CosTransmitted );
    const float Perpendicular =
        ( CosIncident - InRelativeIor * CosTransmitted ) / ( CosIncident + InRelativeIor * CosTransmitted );
    return 0.5 * ( Square( Parallel ) + Square( Perpendicular ) );
}

#endif // LUMEN_PT_MATERIAL_FRESNEL_GLSL
