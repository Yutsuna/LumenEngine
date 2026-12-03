/**
 * @file EngineWindowModule.hpp
 * @brief Window provider: publishes the retained window model, handles the title command.
 */

#pragma once

#include <RuntimeExport.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/NativeWindowEventsService.hpp>

#include <Launch/LaunchEngineConfig.hpp>

#include <Memory/SharedPtr.hpp>

#include <Services/WindowService.hpp>

namespace Lumen
{

class FGenericWindow;

namespace Runtime
{

    /**
     * @class FEngineWindowModule
     * @brief Owns the native window; its dependency on the application is a request subscription.
     */
    class RUNTIME_EXPORT FEngineWindowModule final : public FEngineModule
    {
    public:

        FEngineWindowModule ( FEngineBus &InBus, const Launch::FLaunchEngineConfig &InConfig ) noexcept;
        ~FEngineWindowModule () noexcept override;

    public:

        [[nodiscard]] static Bool IsEnabled ( const Launch::FLaunchEngineConfig &InConfig ) noexcept;
        [[nodiscard]] TRuntimeResult<void> OnStart () noexcept override;
        void OnStop () noexcept override;

    private:

        void OnNativeWindowResized ( const FNativeWindowResized &InEvent ) noexcept;
        void OnSetTitle ( const FStringView &InTitle ) noexcept;
        void PublishState () noexcept;

    private:

        const Launch::FLaunchEngineConfig *Config = nullptr;
        TSharedPtr<FGenericWindow> Window;
    };

} // namespace Runtime

} // namespace Lumen
