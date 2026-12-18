/**
 * @file ColorTests.cpp
 * @brief Functional tests for Maths::FColor.
 */

#include <Concepts/TriviallyCopyable.hpp>

#include <Maths/Color.hpp>
#include <Maths/Scalar.hpp>
#include <Tests/UnitTest.hpp>

#include <type_traits>

namespace Lumen
{

namespace
{

    /**
     *  Compile-time invariants
     */

    static_assert( sizeof( Maths::FColor ) == sizeof( Maths::FVec4f ) );
    static_assert( Concepts::CTriviallyCopyable<Maths::FColor> );
    static_assert( std::is_base_of_v<Maths::FVec4f, Maths::FColor> );

    static_assert( Maths::FColor::FromHex( 0x000000U ) == Maths::FVec4f( 0.0F, 0.0F, 0.0F, 1.0F ) );
    static_assert( Maths::FColor::FromHex( 0xFFFFFFU ) == Maths::FVec4f( 1.0F, 1.0F, 1.0F, 1.0F ) );
    static_assert( Maths::FColor::FromHex( 0xFF0000U ) == Maths::FVec4f( 1.0F, 0.0F, 0.0F, 1.0F ) );
    static_assert( Maths::FColor( 0.25F, 0.5F, 0.75F, 0.5F ).WithAlpha( 0.25F ) == Maths::FColor( 0.25F, 0.5F, 0.75F, 0.25F ) );
    static_assert( Maths::FColor( 0.25F, 0.5F, 0.75F, 0.5F ).Premultiplied() == Maths::FColor( 0.125F, 0.25F, 0.375F, 0.5F ) );
    static_assert( Maths::FColor( 1.0F, 1.0F, 1.0F, 0.0F ).Premultiplied() == Maths::FColor( 0.0F, 0.0F, 0.0F, 0.0F ) );
    static_assert( Maths::FColor::Mix( Maths::FColor( 0.0F, 0.0F, 0.0F, 0.0F ), Maths::FColor( 1.0F, 1.0F, 1.0F, 1.0F ), 0.5F ) ==
                   Maths::FColor( 0.5F, 0.5F, 0.5F, 0.5F ) );
    static_assert( Maths::FColor::Mix( Maths::FColor( 0.1F, 0.2F, 0.3F, 0.4F ), Maths::FColor( 0.9F, 0.8F, 0.7F, 0.6F ), 0.0F ) ==
                   Maths::FColor( 0.1F, 0.2F, 0.3F, 0.4F ) );
    static_assert( Maths::FColor::Mix( Maths::FColor( 0.1F, 0.2F, 0.3F, 0.4F ), Maths::FColor( 0.9F, 0.8F, 0.7F, 0.6F ), 1.0F ) ==
                   Maths::FColor( 0.9F, 0.8F, 0.7F, 0.6F ) );

} // namespace

LUMEN_TEST( Color, DefaultsToTransparentBlackAndAlphaIsOneByDefault )
{
    const Maths::FColor Defaulted;
    LUMEN_CHECK_TRUE( Defaulted == Maths::FVec4f( 0.0F, 0.0F, 0.0F, 0.0F ) );

    const Maths::FColor Opaque{ 0.25F, 0.5F, 0.75F };
    LUMEN_CHECK_EQ( Opaque.R, 0.25F );
    LUMEN_CHECK_EQ( Opaque.G, 0.5F );
    LUMEN_CHECK_EQ( Opaque.B, 0.75F );
    LUMEN_CHECK_EQ( Opaque.A, 1.0F );
}

LUMEN_TEST( Color, FromHexSplitsTheChannelsAndMasksHigherBits )
{
    const Maths::FColor Color = Maths::FColor::FromHex( 0x1E1E2EU );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Color.X, 30.0F / 255.0F, 1.0e-6F ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Color.Y, 30.0F / 255.0F, 1.0e-6F ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Color.Z, 46.0F / 255.0F, 1.0e-6F ) );
    LUMEN_CHECK_EQ( Color.W, 1.0F );

    const Maths::FColor Masked = Maths::FColor::FromHex( 0xAB123456U );
    LUMEN_CHECK_TRUE( Masked == Maths::FColor::FromHex( 0x123456U ) );
}

LUMEN_TEST( Color, WithAlphaKeepsTheChannelsAndMixInterpolatesEveryChannel )
{
    const Maths::FColor Base{ 0.2F, 0.4F, 0.6F, 0.8F };
    const Maths::FColor Faded = Base.WithAlpha( 0.25F );
    LUMEN_CHECK_TRUE( Faded == Maths::FColor( 0.2F, 0.4F, 0.6F, 0.25F ) );

    const Maths::FColor From{ 0.0F, 0.2F, 0.4F, 1.0F };
    const Maths::FColor To{ 1.0F, 0.6F, 0.8F, 0.5F };
    const Maths::FColor Quarter = Maths::FColor::Mix( From, To, 0.25F );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Quarter.X, 0.25F, 1.0e-6F ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Quarter.Y, 0.3F, 1.0e-6F ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Quarter.Z, 0.5F, 1.0e-6F ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Quarter.W, 0.875F, 1.0e-6F ) );
}

LUMEN_TEST( Color, PremultipliedScalesRgbByAlphaAndKeepsAlpha )
{
    const Maths::FColor Color{ 0.2F, 0.4F, 0.6F, 0.5F };
    const Maths::FColor Premultiplied = Color.Premultiplied();
    LUMEN_CHECK_TRUE( Maths::IsEqual( Premultiplied.R, 0.1F, 1.0e-6F ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Premultiplied.G, 0.2F, 1.0e-6F ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Premultiplied.B, 0.3F, 1.0e-6F ) );
    LUMEN_CHECK_EQ( Premultiplied.A, 0.5F );

    const Maths::FColor Opaque{ 0.2F, 0.4F, 0.6F };
    LUMEN_CHECK_TRUE( Opaque.Premultiplied() == Opaque );
}

LUMEN_TEST( Color, BindsToVectorApisAsItsBase )
{
    const Maths::FColor Color{ 0.1F, 0.2F, 0.3F, 0.4F };
    const Maths::FVec4f &AsVector = Color;
    LUMEN_CHECK_TRUE( AsVector == Maths::FVec4f( 0.1F, 0.2F, 0.3F, 0.4F ) );
}

} // namespace Lumen
