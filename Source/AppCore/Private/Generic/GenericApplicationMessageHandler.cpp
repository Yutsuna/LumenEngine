/**
 * @file GenericApplicationMessageHandler.cpp
 * @brief Default Implementation of the FGenericApplicationMessageHandler class for handling application messages.
 */

#include <Core/CoreDefinitions.hpp>
#include <Generic/GenericApplicationMessageHandler.hpp>

/**
 * INFO: Application lifecycle messages.
 */

void Lumen::FGenericApplicationMessageHandler::OnRequestExit () noexcept
{
    /** Empty */
}

void Lumen::FGenericApplicationMessageHandler::OnQuit () noexcept
{
    /** Empty */
}

/** INFO: Window messages. */

void Lumen::FGenericApplicationMessageHandler::OnOSPaint ( const TSharedRef<FGenericWindow> LUMEN_UNUSED &InWindow ) noexcept
{
    /** Empty */
}

void Lumen::FGenericApplicationMessageHandler::OnWindowMoved ( const TSharedRef<FGenericWindow> LUMEN_UNUSED &InWindow ) noexcept
{
    /** Empty */
}

void Lumen::FGenericApplicationMessageHandler::OnWindowResized (
    const TSharedRef<FGenericWindow> LUMEN_UNUSED &InWindow ) noexcept
{
    /** Empty */
}

void Lumen::FGenericApplicationMessageHandler::OnWindowMetricsChanged (
    const TSharedRef<FGenericWindow> LUMEN_UNUSED &InWindow ) noexcept
{
    /** Empty */
}

void Lumen::FGenericApplicationMessageHandler::OnWindowFocusChanged ( const TSharedRef<FGenericWindow> LUMEN_UNUSED &InWindow,
                                                                      Bool LUMEN_UNUSED bFocused ) noexcept
{
    /** Empty */
}

/** INFO: Mouse messages. */

void Lumen::FGenericApplicationMessageHandler::OnMouseDown ( EMouseButton::Type LUMEN_UNUSED InMouseButton ) noexcept
{
    /** Empty */
}

void Lumen::FGenericApplicationMessageHandler::OnMouseUp ( EMouseButton::Type LUMEN_UNUSED InMouseButton ) noexcept
{
    /** Empty */
}

void Lumen::FGenericApplicationMessageHandler::OnMouseDoubleClick ( EMouseButton::Type LUMEN_UNUSED InMouseButton ) noexcept
{
    /** Empty */
}

void Lumen::FGenericApplicationMessageHandler::OnMouseMove ( Int32 LUMEN_UNUSED InX, Int32 LUMEN_UNUSED InY ) noexcept
{
    /** Empty */
}

void Lumen::FGenericApplicationMessageHandler::OnMouseWheel ( Int32 LUMEN_UNUSED InDelta ) noexcept
{
    /** Empty */
}

/**
 * INFO: Keyboard messages.
 */

void Lumen::FGenericApplicationMessageHandler::OnKeyDown ( const FGenericKeyEvent LUMEN_UNUSED &InEvent ) noexcept
{
    /** Empty */
}

void Lumen::FGenericApplicationMessageHandler::OnKeyUp ( const FGenericKeyEvent LUMEN_UNUSED &InEvent ) noexcept
{
    /** Empty */
}

/**
 * INFO: Text messages.
 */

void Lumen::FGenericApplicationMessageHandler::OnTextInput ( const UInt32 LUMEN_UNUSED InCodePoint ) noexcept
{
    /** Empty */
}
