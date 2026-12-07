/**
 * @file LaunchGameBootstrap.hpp
 * @brief Bootstraps the game launch process.
 */

#pragma once

#include <LaunchExport.hpp>

#include <Engine/EngineRuntime.hpp>
#include <Launch/LaunchError.hpp>
#include <Services/MulticastDelegate.hpp>

#include <Logging/Logger.hpp>
#include <Memory/UniquePtr.hpp>

#include <utility>

namespace Lumen
{

namespace Launch
{

    /**
     * @typedef FLaunchGameBootstrap
     * @brief Composition callback invoked on the Runtime before Start.
     */
    using FLaunchGameBootstrap = TDelegateCallback<Runtime::FEngineRuntime &>;

    /**
     * @brief Registers the game composition hook.
     *        The last registration wins.
     *        An empty callback restores the engine-only composition.
     *
     * @param InBoostrap Callback appending game modules through the Runtime
     */
    LAUNCH_EXPORT void RegisterGameBootstrap ( FLaunchGameBootstrap &InBoostrap ) noexcept;

    /**
     * @return The registered game composition hook, empty when no game registered one.
     */
    [[nodiscard]] LAUNCH_EXPORT const FLaunchGameBootstrap &GetGameBootstrap () noexcept;

    /**
     * @struct TGameBootstrapRegistrar
     * @brief Helper registering a game module bootstrap at dynamic startup.
     * @details FLaunchGameBootstrap only stores a context pointer and a function
     *          pointer, so the game module type is baked into the Invoke thunk
     *          instantiated here. The game module type must be constructible
     *          from a Runtime::FEngineBus & and derive from Runtime::FEngineModule.
     */
    template <typename GameModuleType> struct TGameBootstrapRegistrar
    {
        TGameBootstrapRegistrar () noexcept
        {
            FLaunchGameBootstrap Bootstrap{
                .Context  = nullptr,
                .Function = &TGameBootstrapRegistrar::Invoke,
            };
            RegisterGameBootstrap( Bootstrap );
        }

    private:

        static void Invoke ( void *InContext, Runtime::FEngineRuntime &InRuntime ) noexcept
        {
            static_cast<void>( InContext );

            auto Module = MakeUnique<GameModuleType>( InRuntime.GetBus() );
            if ( auto Added = InRuntime.AddModule( std::move( Module ) ); not Added ) [[unlikely]]
            {
                LUMEN_LOG_ERROR( LaunchLog, "Game bootstrap failed: {}", Added.Error().Message );
            }
        }
    };

} // namespace Launch

} // namespace Lumen

#define LUMEN_LAUNCH_DETAIL_CONCAT_( Left, Right ) Left##Right
#define LUMEN_LAUNCH_DETAIL_CONCAT( Left, Right ) LUMEN_LAUNCH_DETAIL_CONCAT_( Left, Right )

#define LUMEN_REGISTER_GAME_BOOTSTRAP( GameModuleType )                                                                          \
    static inline const ::Lumen::Launch::TGameBootstrapRegistrar<GameModuleType>                                                 \
        LUMEN_LAUNCH_DETAIL_CONCAT( Lumen_GameBootstrapRegistrar_, __LINE__ )
