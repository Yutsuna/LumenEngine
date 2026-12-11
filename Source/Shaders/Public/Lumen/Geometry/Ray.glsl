/**
 * @file Ray.glsl
 * @brief Ray with an explicit validity interval [TMin, TMax].
 */

#ifndef LUMEN_GEOMETRY_RAY_GLSL
#define LUMEN_GEOMETRY_RAY_GLSL

struct FRay
{
    vec3  Origin;
    float TMin;
    vec3  Direction;
    float TMax;
};

/* */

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
