/**
 * @file Constants.glsl
 * @brief Numeric constants shared by every Lumen shader.
 */

#ifndef LUMEN_CORE_CONSTANTS_GLSL
#define LUMEN_CORE_CONSTANTS_GLSL

#define LUMEN_PI 3.14159265358979323846
#define LUMEN_TWO_PI 6.28318530717958647692
#define LUMEN_INV_PI 0.31830988618379067154

/** Fraction of a turn, or of an interval, between two successive points of a sequence that stays evenly spread. */
#define LUMEN_GOLDEN_RATIO 0.618034
/** The same step as an angle, in radians. */
#define LUMEN_GOLDEN_ANGLE 2.399963

/** Floor applied to a divisor so that 1 / x stays finite. */
#define LUMEN_MIN_DIVISOR 1.0e-8

/** Squared-length threshold under which a vector is considered degenerate. */
#define LUMEN_NEARLY_ZERO 1.0e-12

/** Distance meaning "no limit": large but finite, so products with it never produce NaN. */
#define LUMEN_FAR_DISTANCE 1.0e30

#endif // LUMEN_CORE_CONSTANTS_GLSL
