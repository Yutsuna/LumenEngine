/**
 * @file LaunchApplicationModule.hpp
 * @brief Owns the platform application and publishes neutral input events.
 */

#pragma once

#include <RuntimeExport.hpp>

#include <Engine/LaunchEngineModule.hpp>
#include <Engine/Modules/WindowEventSink.hpp>
#include <Generic/GenericApplicationMessageHandler.hpp>
#include <Memory/SharedPtr.hpp>
#include <Services/InputService.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

class FGenericApplication;

namespace Launch
{

    class FLaunchApplicationModule;
    class FLaunchWindowModule;

    /**
     * @class FLaunchMessageHandler
     * @brief Single AppCore handler; forwards values to subscriptions instead of linked decorators.
     */
    class FLaunchMessageHandler final : public FGenericApplicationMessageHandler
    {
    public:

        FLaunchMessageHandler () noexcept = default;
        explicit FLaunchMessageHandler ( FLaunchApplicationModule &InOwner ) noexcept;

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

        FLaunchApplicationModule *Owner = nullptr;
    };

    /**
     * @class FLaunchApplicationModule
     * @brief Owns the platform application and game-thread input delegates.
     */
    class RUNTIME_EXPORT FLaunchApplicationModule final : public TModule<FLaunchApplicationModule>, public IInputService
    {
    public:

        using FProvides                       = TModuleList<IInputService>;
        static constexpr ETickPhase TickPhase = ETickPhase::Input;

        [[nodiscard]] static Bool IsEnabled ( const FLaunchEngineConfig &InConfig ) noexcept;
        [[nodiscard]] TLaunchResult<void> Initialize () noexcept;
        ~FLaunchApplicationModule () noexcept override;

    public:

        void Tick ( Float64 InDeltaSeconds, Float64 InAlpha ) noexcept override;

        [[nodiscard]] FKeyEvent &OnKeyDown () noexcept override;
        [[nodiscard]] FKeyEvent &OnKeyUp () noexcept override;
        [[nodiscard]] FMouseButtonEvent &OnMouseDown () noexcept override;
        [[nodiscard]] FMouseButtonEvent &OnMouseUp () noexcept override;
        [[nodiscard]] FMouseButtonEvent &OnMouseDoubleClick () noexcept override;
        [[nodiscard]] FMouseMoveEvent &OnMouseMove () noexcept override;
        [[nodiscard]] FMouseWheelEvent &OnMouseWheel () noexcept override;

    private:

        [[nodiscard]] FSubscription RegisterWindowEventSink ( IWindowEventSink &InSink ) noexcept;

    private:

        TSharedPtr<FGenericApplication> Application;
        TOptional<TSharedRef<FLaunchMessageHandler>> MessageHandler;
        FKeyEvent KeyDown{ 16ULL };
        FKeyEvent KeyUp{ 16ULL };
        FMouseButtonEvent MouseDown{ 8ULL };
        FMouseButtonEvent MouseUp{ 8ULL };
        FMouseButtonEvent MouseDoubleClick{ 8ULL };
        FMouseMoveEvent MouseMove{ 8ULL };
        FMouseWheelEvent MouseWheel{ 8ULL };
        TMulticastDelegate<const FGenericWindow &> WindowEvents{ 4ULL };

    private:

        friend class FLaunchMessageHandler;
        friend class FLaunchWindowModule;
    };

} // namespace Launch

} // namespace Lumen
