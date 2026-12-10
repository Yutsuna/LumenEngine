/**
 * @file LaunchGameBootstrap.cpp
 * @brief Process-wide storage of the game composition hook.
 */

#include <Launch/LaunchGameBootstrap.hpp>

/**
 * Private
 */

namespace
{

inline Lumen::Launch::FLaunchGameBootstrap &GameBootstrapStorage () noexcept
{

    /**
     * INFO: Function-local static so game-side static registrars never depend on
     *       initialization order across translation units or libraries.
     */

    static Lumen::Launch::FLaunchGameBootstrap Bootstrap;
    return Bootstrap;
}

} // namespace

/**
 * Public
 */

void Lumen::Launch::RegisterGameBootstrap ( FLaunchGameBootstrap &InBootstrap ) noexcept
{
    GameBootstrapStorage() = InBootstrap;
}

/* */

const Lumen::Launch::FLaunchGameBootstrap &Lumen::Launch::GetGameBootstrap () noexcept
{
    return GameBootstrapStorage();
}
