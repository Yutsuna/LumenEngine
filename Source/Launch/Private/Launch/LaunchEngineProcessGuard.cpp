/**
 * @file LaunchEngineProcessGuard.cpp
 * @brief Owns process-wide pre-launch facilities.
 */

#include <Launch/LaunchEngineProcessGuard.hpp>

#include <Logging/Logger.hpp>

/**
 * Public
 */

Lumen::Launch::FLaunchEngineProcessGuard::FLaunchEngineProcessGuard () noexcept
{
    FLogger::GetInstance().Initialize();
}

/* */

Lumen::Launch::FLaunchEngineProcessGuard::~FLaunchEngineProcessGuard () noexcept
{
    FLogger::GetInstance().Shutdown();
}
