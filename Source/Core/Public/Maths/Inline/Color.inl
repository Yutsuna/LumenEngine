/**
 * @file Color.inl
 * @brief Inline implementation of Maths::FColor.
 */

#pragma once

#include <Maths/Color.hpp>

constexpr Lumen::Maths::FColor::FColor () noexcept : TVec()
{
    /* */
}

/* */

constexpr Lumen::Maths::FColor::FColor ( const Float32 InRed,
                                         const Float32 InGreen,
                                         const Float32 InBlue,
                                         const Float32 InAlpha ) noexcept
    : TVec( InRed, InGreen, InBlue, InAlpha )
{
    /* */
}

/* */

constexpr Lumen::Maths::FColor Lumen::Maths::FColor::Mix ( const FColor &InFrom, const FColor &InTo, const Float32 InT ) noexcept
{
    return { InFrom[0] + ( ( InTo[0] - InFrom[0] ) * InT ), InFrom[1] + ( ( InTo[1] - InFrom[1] ) * InT ),
             InFrom[2] + ( ( InTo[2] - InFrom[2] ) * InT ), InFrom[3] + ( ( InTo[3] - InFrom[3] ) * InT ) };
}

/* */

constexpr Lumen::Maths::FColor Lumen::Maths::FColor::WithAlpha ( const Float32 InAlpha ) const noexcept
{
    return { ( *this )[0], ( *this )[1], ( *this )[2], InAlpha };
}

/* */

constexpr Lumen::Maths::FColor Lumen::Maths::FColor::Premultiplied () const noexcept
{
    const Float32 Alpha = ( *this )[3];
    return { ( *this )[0] * Alpha, ( *this )[1] * Alpha, ( *this )[2] * Alpha, Alpha };
}

/* */

constexpr Lumen::Maths::FColor Lumen::Maths::FColor::FromHex ( const Lumen::UInt32 InRGB ) noexcept
{
    constexpr Lumen::Float32 ChannelScale = 255.0F;
    const Lumen::Float32 Red              = static_cast<Lumen::Float32>( ( InRGB >> 16U ) & 0xFFU ) / ChannelScale;
    const Lumen::Float32 Green            = static_cast<Lumen::Float32>( ( InRGB >> 8U ) & 0xFFU ) / ChannelScale;
    const Lumen::Float32 Blue             = static_cast<Lumen::Float32>( InRGB & 0xFFU ) / ChannelScale;
    return { Red, Green, Blue, 1.0F };
}
