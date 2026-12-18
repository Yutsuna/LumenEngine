/**
 * @file GenericApplicationMessageHandler.hpp
 * @brief Declaration of the FGenericApplicationMessageHandler class for handling application messages.
 */

#pragma once

#include <AppCoreExport.hpp>

#include <Generic/GenericApplicationInput.hpp>
#include <Memory/SharedPtr.hpp>

namespace Lumen
{

class FGenericWindow;

/**
 * @class FGenericApplicationMessageHandler
 * @brief Receives application and window messages dispatched by the platform layer.
 */
class APPCORE_EXPORT FGenericApplicationMessageHandler
{

public:

    virtual ~FGenericApplicationMessageHandler () noexcept = default;

public:

    /** Application message handler */

    /** @brief Called when the application is requested to exit */
    virtual void OnRequestExit () noexcept;

    /** @brief Called when the application is quitting */
    virtual void OnQuit () noexcept;

public:

    /** Window message */

    /** @brief Called when a window needs to be repainted */
    virtual void OnOSPaint ( const TSharedRef<FGenericWindow> &InWindow ) noexcept;

    /** @brief Called when a window is moved */
    virtual void OnWindowMoved ( const TSharedRef<FGenericWindow> &InWindow ) noexcept;

    /** @brief Called when a window is resized */
    virtual void OnWindowResized ( const TSharedRef<FGenericWindow> &InWindow ) noexcept;

    /** @brief Called when a window's logical size, drawable size or content scale changes */
    virtual void OnWindowMetricsChanged ( const TSharedRef<FGenericWindow> &InWindow ) noexcept;

    /** @brief Called when a window gains or loses keyboard focus */
    virtual void OnWindowFocusChanged ( const TSharedRef<FGenericWindow> &InWindow, Bool bFocused ) noexcept;

public:

    /** Mouse message handler */

    /** @brief Called when a mouse button is pressed */
    virtual void OnMouseDown ( EMouseButton::Type InMouseButton ) noexcept;

    /** @brief Called when a mouse button is released */
    virtual void OnMouseUp ( EMouseButton::Type InMouseButton ) noexcept;

    /** @brief Called when a mouse button is double-clicked */
    virtual void OnMouseDoubleClick ( EMouseButton::Type InMouseButton ) noexcept;

    /** @brief Called when a mouse is moved */
    virtual void OnMouseMove ( Int32 InX, Int32 InY ) noexcept;

    /** @brief Called when the mouse wheel is scrolled */
    virtual void OnMouseWheel ( Int32 InDelta ) noexcept;

public:

    /** Keyboard message handler */

    /** @brief Called when a key is pressed */
    virtual void OnKeyDown ( const FGenericKeyEvent &InEvent ) noexcept;

    /** @brief Called when a key is released */
    virtual void OnKeyUp ( const FGenericKeyEvent &InEvent ) noexcept;

public:

    /** Text message handler */

    /** @brief Called for each typed character (never a control character), while text input is enabled. */
    virtual void OnTextInput ( UInt32 InCodePoint ) noexcept;
};

} // namespace Lumen