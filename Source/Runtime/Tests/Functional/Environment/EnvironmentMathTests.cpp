/**
 * @file EnvironmentMathTests.cpp
 * @brief Functional tests of the pure solar maths of the environment provider.
 */

#include <Engine/Modules/EnvironmentMath.hpp>
#include <Maths/Scalar.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    using Runtime::Internal::ComputeSunState;
    using Runtime::Internal::FSunState;

    /** @brief Absolute tolerance comparison for unit-vector components. */
    [[nodiscard]] Bool Near ( const Float32 InValue, const Float32 InExpected, const Float32 InTolerance ) noexcept
    {
        return Maths::Abs( InValue - InExpected ) <= InTolerance;
    }

} // namespace

LUMEN_TEST( EnvironmentMath, EquinoxNoonStandsSouthAtMidLatitude )
{
    /* Day 80 is near the spring equinox (declination about -0.5 degrees). */
    const FSunState Sun = ComputeSunState( 12.0, 45.0F, 80U, 0.53F, 1.0F, 2.0F );

    LUMEN_CHECK( Near( Sun.Direction.Y, 0.70F, 0.03F ) );
    LUMEN_CHECK( Near( Sun.Direction.X, 0.0F, 0.05F ) );
    LUMEN_CHECK( Sun.Direction.Z < -0.6F );
    LUMEN_CHECK( Near( Sun.Direction.Length(), 1.0F, 1.0e-4F ) );
    LUMEN_CHECK( Near( Sun.CosAngularRadius, 0.9999893F, 1.0e-6F ) );
}

LUMEN_TEST( EnvironmentMath, MidnightIsBelowHorizonAndBlack )
{
    const FSunState Sun = ComputeSunState( 0.0, 45.0F, 80U, 0.53F, 1.0F, 2.0F );

    LUMEN_CHECK( Sun.Direction.Y < 0.0F );
    LUMEN_CHECK_EQ( Sun.SunColor.X, 0.0F );
    LUMEN_CHECK_EQ( Sun.SunColor.Y, 0.0F );
    LUMEN_CHECK_EQ( Sun.SunColor.Z, 0.0F );
}

LUMEN_TEST( EnvironmentMath, SolsticesOrderNoonAltitude )
{
    const FSunState Summer  = ComputeSunState( 12.0, 45.0F, 172U, 0.53F, 1.0F, 2.0F );
    const FSunState Equinox = ComputeSunState( 12.0, 45.0F, 80U, 0.53F, 1.0F, 2.0F );
    const FSunState Winter  = ComputeSunState( 12.0, 45.0F, 355U, 0.53F, 1.0F, 2.0F );

    LUMEN_CHECK( Summer.Direction.Y > Equinox.Direction.Y );
    LUMEN_CHECK( Equinox.Direction.Y > Winter.Direction.Y );
}

LUMEN_TEST( EnvironmentMath, SouthernHemisphereSeesNoonSunInTheNorth )
{
    const FSunState Sun = ComputeSunState( 12.0, -45.0F, 80U, 0.53F, 1.0F, 2.0F );

    LUMEN_CHECK( Sun.Direction.Z > 0.6F );
    LUMEN_CHECK( Near( Sun.Direction.Y, 0.70F, 0.03F ) );
}

LUMEN_TEST( EnvironmentMath, SunriseStandsInTheEast )
{
    const FSunState Sun = ComputeSunState( 6.0, 45.0F, 80U, 0.53F, 1.0F, 2.0F );

    LUMEN_CHECK( Sun.Direction.X > 0.5F );
    LUMEN_CHECK( Near( Sun.Direction.Y, 0.0F, 0.05F ) );
}

LUMEN_TEST( EnvironmentMath, LowSunReddensAndIntensityScales )
{
    const FSunState Noon    = ComputeSunState( 12.0, 45.0F, 80U, 0.53F, 1.0F, 2.0F );
    const FSunState Evening = ComputeSunState( 17.0, 0.0F, 80U, 0.53F, 1.0F, 2.0F );

    /* Channel order: red least extinct, blue most. */
    LUMEN_CHECK( Noon.SunColor.X >= Noon.SunColor.Y and Noon.SunColor.Y >= Noon.SunColor.Z );
    LUMEN_CHECK( Noon.SunColor.X > 0.6F and Noon.SunColor.X <= 1.0F );
    LUMEN_CHECK( Noon.SunColor.Z > 0.5F );

    /* The blue/red ratio drops toward the horizon. */
    LUMEN_CHECK( Evening.SunColor.Z / Evening.SunColor.X < Noon.SunColor.Z / Noon.SunColor.X );

    const FSunState Double = ComputeSunState( 12.0, 45.0F, 80U, 0.53F, 2.0F, 2.0F );
    LUMEN_CHECK( Near( Double.SunColor.X, 2.0F * Noon.SunColor.X, 1.0e-6F ) );
    LUMEN_CHECK( Near( Double.SunColor.Z, 2.0F * Noon.SunColor.Z, 1.0e-6F ) );
}

} // namespace Lumen
