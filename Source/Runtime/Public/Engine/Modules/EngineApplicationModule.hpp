/**
 * @file EngineApplicationModule.hpp
 * @brief Application provider: owns the platform application, publishes input/exit/native-window topics.
 */

#pragma once

#include <RuntimeExport.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/NativeWindowEventsService.hpp>

#include <Generic/GenericApplicationMessageHandler.hpp>

#include <Launch/LaunchEngineConfig.hpp>

#include <Memory/SharedPtr.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

class FGenericApplication;

namespace Runtime
{

    class FEngineApplicationModule;

    /**
     * @class FEngineMessageHandler
     * @brief Single AppCore handler; publishes topics on the owner's bus instead of linked decorators.
     */
    class FEngineMessageHandler final : public FGenericApplicationMessageHandler
    {
    public:

        FEngineMessageHandler () noexcept = default;
        explicit FEngineMessageHandler ( FEngineApplicationModule &InOwner ) noexcept;

    public:

        void OnRequestExit () noexcept override;
        void OnQuit () noexcept override;
        void OnWindowResized ( const TSharedRef<FGenericWindow> &InWindow ) noexcept override;
        void OnKeyDown ( EKeys::Type InKey, Bool bIsRepeated ) noexcept override;
        void OnKeyUp ( EKeys::Type InKey, Bool bIsRepeated ) noexcept override;
        void OnMouseDown ( EMouseButton::Type InMouseButton ) noexcept override;
        void OnMouseUp ( EMouseButton::Type InMouseButton ) noexcept override;
        void OnMouseDoubleClick ( EMouseButton::Type InMouseButton ) noexcept override;
        void OnMouseMove ( Int32 InX, Int32 InY ) noexcept override;
        void OnMouseWheel ( Int32 InDelta ) noexcept override;

    private:

        FEngineApplicationModule *Owner = nullptr;
    };

    /**
     * @class FEngineApplicationModule
     * @brief Pumps platform messages on Frame.Input; everything it emits is a topic.
     */
    class RUNTIME_EXPORT FEngineApplicationModule final : public FEngineModule
    {
    public:

        explicit FEngineApplicationModule ( FEngineBus &InBus ) noexcept;
        ~FEngineApplicationModule () noexcept override;

    public:

        [[nodiscard]] static Bool IsEnabled ( const Launch::FLaunchEngineConfig &InConfig ) noexcept;
        [[nodiscard]] TRuntimeResult<void> OnStart () noexcept override;
        void OnStop () noexcept override;

    private:

        void OnTickInput ( const FBusFrameTick &InTick ) noexcept;
        [[nodiscard]] TSharedPtr<FGenericWindow> OnCreateNativeWindow ( const FNativeWindowDesc &InDesc ) noexcept;

    private:

        TSharedPtr<FGenericApplication> Application;
        TOptional<TSharedRef<FEngineMessageHandler>> MessageHandler;

        friend class FEngineMessageHandler;
    };

} // namespace Runtime

} // namespace Lumen
