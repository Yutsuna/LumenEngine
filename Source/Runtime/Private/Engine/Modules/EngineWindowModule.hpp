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

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        void OnNativeWindowMetricsChanged ( const FGenericWindow *const &InWindow ) noexcept;
        void OnSetTitle ( const FBusRequestContext &, const FStringView &InTitle ) noexcept;
        void PublishState () noexcept;

    private:

        const FEngineConfig &Config;
        TSharedPtr<FGenericWindow> Window;
    };

} // namespace Runtime

} // namespace Lumen
