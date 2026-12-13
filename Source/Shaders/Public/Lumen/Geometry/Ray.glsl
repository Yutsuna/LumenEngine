/**
 * @file Ray.glsl
 * @brief Ray with an explicit validity interval [TMin, TMax].
 */

#ifndef LUMEN_GEOMETRY_RAY_GLSL
#define LUMEN_GEOMETRY_RAY_GLSL

/**
 * @struct FRay
 * @brief Ray with an explicit validity interval [TMin, TMax].
 */
struct FRay
{
    vec3 Origin;
    float TMin;
    vec3 Direction;
    float TMax;
};

/* */

/**
 * @brief Constructs a ray with the given origin, direction, and validity interval.
 *
 * @param InOrigin Ray origin.
 * @param InDirection Ray direction.
 * @param InTMin Minimum validity interval.
 * @param InTMax Maximum validity interval.
 */
FRay MakeRay ( const vec3 InOrigin, const vec3 InDirection, const float InTMin, const float InTMax )
{
    FRay Ray;
    Ray.Origin    = InOrigin;
    Ray.TMin      = InTMin;
    Ray.Direction = InDirection;
    Ray.TMax      = InTMax;
    return Ray;
}

#endif // LUMEN_GEOMETRY_RAY_GLSL
