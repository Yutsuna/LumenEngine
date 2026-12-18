/**
 * @file ConsoleCurtain.cpp
 * @brief Console drop-down animation.
 */

#include <View/ConsoleCurtain.hpp>

#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

/** @brief From hidden to fully down. */
inline constexpr Lumen::Float64 TravelSeconds = 0.12;

} // namespace

/**
 * Public
 */

void Lumen::DevConsole::FConsoleCurtain::Open () noexcept
{
    bOpen = true;
}

/* */

void Lumen::DevConsole::FConsoleCurtain::Close () noexcept
{
    bOpen = false;
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleCurtain::IsOpen () const noexcept
{
    return bOpen;
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleCurtain::IsHidden () const noexcept
{
    return not bOpen and Progress <= 0.0F;
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleCurtain::Advance ( const Float64 InDeltaSeconds ) noexcept
{
    const Float32 Step     = static_cast<Float32>( InDeltaSeconds / TravelSeconds );
    const Float32 Previous = Progress;
    Progress               = Maths::Clamp( Progress + ( bOpen ? Step : -Step ), 0.0F, 1.0F );

    return Progress < Previous or Progress > Previous;
}

/* */

Lumen::Float32 Lumen::DevConsole::FConsoleCurtain::GetOpening () const noexcept
{
    return Progress * Progress * ( 3.0F - ( 2.0F * Progress ) );
}
