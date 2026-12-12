/**
 * @file EnvironmentMath.cpp
 * @brief Implementations of the pure environment solar maths.
 */

#include <Engine/Modules/EnvironmentMath.hpp>

#include <Maths/Scalar.hpp>

/**
 * Public
 */

Lumen::Runtime::Internal::FSunState Lumen::Runtime::Internal::ComputeSunState ( const Float64 InHoursFractional,
                                                                                const Float32 InLatitudeDegrees,
                                                                                const UInt32 InDayOfYear,
                                                                                const Float32 InAngularDiameterDegrees,
                                                                                const Float32 InIntensity,
                                                                                const Float32 InTurbidity ) noexcept
{
    /* Solar declination and hour angle, in radians. */
    const Float64 DayAngle     = Maths::TwoPi<Float64> / 365.0 * ( static_cast<Float64>( InDayOfYear ) + 10.0 );
    const Float64 Declination  = -23.44 * Maths::DegToRad<Float64> * Maths::Cos( DayAngle );
    const Float64 Latitude     = static_cast<Float64>( InLatitudeDegrees ) * Maths::DegToRad<Float64>;
    const Float64 HourAngle    = ( InHoursFractional - 12.0 ) * ( Maths::Pi<Float64> / 12.0 );
    const Float64 SinDecl      = Maths::Sin( Declination );
    const Float64 CosDecl      = Maths::Cos( Declination );
    const Float64 SinLatitude  = Maths::Sin( Latitude );
    const Float64 CosLatitude  = Maths::Cos( Latitude );
    const Float64 SinHourAngle = Maths::Sin( HourAngle );
    const Float64 CosHourAngle = Maths::Cos( HourAngle );

    /* Equatorial-to-horizontal rotation: (east, up, north) of the sun direction. */
    const Float64 East  = -CosDecl * SinHourAngle;
    const Float64 North = SinDecl * CosLatitude - CosDecl * CosHourAngle * SinLatitude;
    const Float64 Up    = SinLatitude * SinDecl + CosLatitude * CosDecl * CosHourAngle;

    FSunState State;
    State.Direction =
        Maths::FVec3f{ static_cast<Float32>( East ), static_cast<Float32>( Up ), static_cast<Float32>( North ) }.NormalizeOr(
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F } );

    /* Airmass extinction: blue is absorbed first, so a low sun reddens. No light below the horizon. */
    if ( Up > 0.0 )
    {
        const Float64 Airmass       = Maths::Clamp( 1.0 / Maths::Max( Up, 0.02 ), 1.0, 50.0 );
        const Float64 OpticalFactor = static_cast<Float64>( InTurbidity ) * Airmass;
        const Float64 Intensity     = static_cast<Float64>( InIntensity );
        State.SunColor              = Maths::FVec3f{ static_cast<Float32>( Intensity * Maths::Exp( -0.06 * OpticalFactor ) ),
                                                     static_cast<Float32>( Intensity * Maths::Exp( -0.10 * OpticalFactor ) ),
                                                     static_cast<Float32>( Intensity * Maths::Exp( -0.16 * OpticalFactor ) ) };
    }

    const Float64 RadiusRadians = static_cast<Float64>( InAngularDiameterDegrees ) * 0.5 * Maths::DegToRad<Float64>;
    State.CosAngularRadius      = static_cast<Float32>( Maths::Cos( RadiusRadians ) );
    return State;
}
