/**
 * @file EnvironmentMath.hpp
 * @brief Pure solar-position and sun-colour computation of the environment provider.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Vec.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FSunState
         * @brief Render-facing sun derived from authored time and place.
         * @details Direction is the unit vector pointing from the scene toward the sun;
         *          SunColor is the perpendicular solar irradiance (already folding the
         *          authored intensity and the airmass extinction), black below the horizon.
         */
        struct FSunState final
        {
            Maths::FVec3f Direction  = { 0.0F, 1.0F, 0.0F };
            Maths::FVec3f SunColor   = { 0.0F, 0.0F, 0.0F };
            Float32 CosAngularRadius = 1.0F;
        };

        /**
         * @brief Computes the sun state of one authored clock reading.
         * @details World convention: +X east, +Y up, +Z north (the sun stands due south at
         *          local noon in the northern hemisphere). Solar declination follows
         *          delta = -23.44 deg * cos(2pi/365 * (DayOfYear + 10)) and the direction is
         *          built from the equatorial-to-horizontal rotation of the hour angle, which is
         *          mathematically the azimuth/elevation pair without its pole and zenith
         *          singularities. Colour: a simplified airmass 1/max(sinAlt, 0.02) (clamped)
         *          extinguishes the authored intensity per channel, blue first, so low suns
         *          turn orange; below the horizon the colour is exactly black. Inputs are
         *          validated by the environment provider; this function assumes finite values.
         * @return The sun direction, irradiance colour and cosine of the solar angular radius.
         */
        [[nodiscard]] FSunState ComputeSunState ( Float64 InHoursFractional,
                                                  Float32 InLatitudeDegrees,
                                                  UInt32 InDayOfYear,
                                                  Float32 InAngularDiameterDegrees,
                                                  Float32 InIntensity,
                                                  Float32 InTurbidity ) noexcept;

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
