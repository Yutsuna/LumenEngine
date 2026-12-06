/**
 * @file EngineWindowModule.hpp
 * @brief Native window provider behind the retained Window service model.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>
#include <Memory/SharedPtr.hpp>
#include <Services/NativeWindowEventsService.hpp>
#include <Services/WindowService.hpp>

namespace Lumen
{

class FGenericWindow;

namespace Runtime
{

    /**
     * @class FEngineWindowModule
     * @brief Provides the native window for the application.
     */
    class FEngineWindowModule final : public FEngineModule
    {
    public:

        FEngineWindowModule ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept;
        ~FEngineWindowModule () noexcept override;

    public:

        [[nodiscard]] static Bool IsEnabled ( const FEngineConfig &InConfig ) noexcept;
        [[nodiscard]] TRuntimeResult<void> OnStart () noexcept override;
        void OnStop () noexcept override;

    private:

        void OnNativeWindowResized ( const FGenericWindow *const &InWindow ) noexcept;
        void OnSetTitle ( const FStringView &InTitle ) noexcept;
        void PublishState () noexcept;

    private:

        const FEngineConfig &Config;
        TSharedPtr<FGenericWindow> Window;
    };

} // namespace Runtime

} // namespace Lumen
