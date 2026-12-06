/**
 * @file EngineApplicationModule.hpp
 * @brief Native application provider and platform-message translation.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/NativeWindowEventsService.hpp>

#include <Generic/GenericApplicationMessageHandler.hpp>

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
     * @brief Handles messages from the native application.
     */
    class FEngineMessageHandler final : public FGenericApplicationMessageHandler
    {
    public:

        FEngineMessageHandler () noexcept = default;
        explicit FEngineMessageHandler ( FEngineApplicationModule &InOwner ) noexcept;

    public:

        /** @brief Called when the application requests to exit.*/
        void OnRequestExit () noexcept override;

        /** @brief Called when the application quits.*/
        void OnQuit () noexcept override;

        /** @brief Called when the window is resized.*/
        void OnWindowResized ( const TSharedRef<FGenericWindow> &InWindow ) noexcept override;

        /** @brief Called when a key is pressed.*/
        void OnKeyDown ( EKeys::Type InKey, Bool bIsRepeated ) noexcept override;

        /** @brief Called when a key is released.*/
        void OnKeyUp ( EKeys::Type InKey, Bool bIsRepeated ) noexcept override;

        /** @brief Called when a mouse button is pressed.*/
        void OnMouseDown ( EMouseButton::Type InMouseButton ) noexcept override;

        /** @brief Called when a mouse button is released.*/
        void OnMouseUp ( EMouseButton::Type InMouseButton ) noexcept override;

        /** @brief Called when a mouse button is double-clicked.*/
        void OnMouseDoubleClick ( EMouseButton::Type InMouseButton ) noexcept override;

        /** @brief Called when the mouse is moved.*/
        void OnMouseMove ( Int32 InX, Int32 InY ) noexcept override;

        /** @brief Called when the mouse wheel is scrolled.*/
        void OnMouseWheel ( Int32 InDelta ) noexcept override;

    private:

        FEngineApplicationModule *Owner = nullptr;
    };

    /**
     * @class FEngineApplicationModule
     * @brief The engine application module.
     */
    class FEngineApplicationModule final : public FEngineModule
    {
    public:

        explicit FEngineApplicationModule ( FEngineBus &InBus ) noexcept;
        ~FEngineApplicationModule () noexcept override;

    public:

        /** @return Whether the engine application module is enabled. */

        [[nodiscard]] static Bool IsEnabled ( const FEngineConfig &InConfig ) noexcept;

        /** @brief Called when the engine application module is started. */
        [[nodiscard]] TRuntimeResult<void> OnStart () noexcept override;

        /** @brief Called when the engine application module is stopped. */
        void OnStop () noexcept override;

    private:

        void OnTickInput ( const FBusFrameTick &InTick ) noexcept;
        [[nodiscard]] TSharedPtr<FGenericWindow>
        OnCreateNativeWindow ( const TSharedRef<FGenericWindowDescription> &InDescription ) noexcept;

    private:

        TSharedPtr<FGenericApplication> Application;
        TOptional<TSharedRef<FEngineMessageHandler>> MessageHandler;
        friend class FEngineMessageHandler;
    };

} // namespace Runtime

} // namespace Lumen
