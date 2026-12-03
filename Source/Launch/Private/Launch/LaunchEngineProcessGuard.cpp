/**
 * @file LaunchEngineProcessGuard.cpp
 * @brief RAII Owner Launch Services Implementation
 */

#include <Launch/LaunchEngineProcessGuard.hpp>

#include <HAL/PlatformSignal.hpp>
#include <Logging/Logger.hpp>

/**
 * Private
 */

namespace
{

inline void OnSignal ( const Lumen::HAL::ESystemSignal::Type InSignal, const Lumen::AnsiChar *InMessage ) noexcept
{
    Lumen::FLogger::Flush( InMessage );
    Lumen::HAL::FPlatformSignal::Unbind( InSignal );
    Lumen::HAL::FPlatformSignal::Raise( InSignal );
}

void OnInterruptSignal ( const Lumen::HAL::ESystemSignal::Type InSignal ) noexcept
{
    OnSignal( InSignal, "Interrupt signal received: requesting engine shutdown..." );
}

void OnTerminateSignal ( const Lumen::HAL::ESystemSignal::Type InSignal ) noexcept
{
    OnSignal( InSignal, "Terminate signal received: requesting engine shutdown..." );
}

} // namespace

/**
 * Public
 */

Lumen::Launch::FLaunchEngineProcessGuard::FLaunchEngineProcessGuard () noexcept
{
    HAL::FPlatformSignal::Bind( HAL::ESystemSignal::Interrupt, &OnInterruptSignal );
    HAL::FPlatformSignal::Bind( HAL::ESystemSignal::Terminate, &OnTerminateSignal );

    FLogger::GetInstance().Initialize();
}

Lumen::Launch::FLaunchEngineProcessGuard::~FLaunchEngineProcessGuard () noexcept
{
    FLogger::GetInstance().Shutdown();

    HAL::FPlatformSignal::Unbind( HAL::ESystemSignal::Interrupt );
    HAL::FPlatformSignal::Unbind( HAL::ESystemSignal::Terminate );
}
