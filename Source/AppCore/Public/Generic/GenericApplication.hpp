/**
 * @file GenericApplication.hpp
 * @brief Base class for platform-independent application management.
 */

#pragma once

#include <AppCoreExport.hpp>

#include <Memory/SharedPtr.hpp>

namespace Lumen
{

class FGenericWindow;
struct FGenericWindowDescription;
class FGenericApplicationMessageHandler;

class APPCORE_EXPORT FGenericApplication
{

public:

    FGenericApplication () noexcept;
    virtual ~FGenericApplication () noexcept = default;

public:

    /** @brief Sets the message handler for the application. */
    void SetMessageHandler ( const TSharedRef<FGenericApplicationMessageHandler> &InMessageHandler ) noexcept;

    /** @return The message handler for the application. */
    [[nodiscard]] TSharedPtr<FGenericApplicationMessageHandler> GetMessageHandler () const noexcept;

    /** @brief Initializes a window for the application. */
    virtual void InitializeWindow ( const TSharedRef<FGenericWindow> &InWindow,
                                    const TSharedRef<FGenericWindowDescription> &InDescription,
                                    const TSharedPtr<FGenericWindow> &InParentWindow,
                                    Bool bShowImmediately ) noexcept;

    /** @return The main window for the application. */
    [[nodiscard]] virtual TSharedPtr<FGenericWindow> GetMainWindow () const noexcept;

    /** @brief Polls the messages events */
    virtual void PumpMessages ( Float64 DeltaTime ) noexcept;

    /** @brief Shuts down the application. */
    virtual void Shutdown () noexcept;

public:

    /**
     * @brief Starts or stops the delivery of OnTextInput; disabled by default.
     * @details Key events are unaffected. Enable it only while a text field has the keyboard.
     */
    virtual void SetTextInputEnabled ( Bool bInEnabled ) noexcept;

    /** @return Whether typed characters are currently delivered. */
    [[nodiscard]] Bool IsTextInputEnabled () const noexcept;

public:

    [[nodiscard]] virtual TSharedRef<FGenericWindow> MakeWindow () noexcept;

protected:

    /** @brief The single gate every platform delivers typed characters through: enabled and printable only. */
    void DispatchTextInput ( UInt32 InCodePoint ) noexcept;

protected:

    TSharedPtr<FGenericApplicationMessageHandler> MessageHandler;
    TSharedPtr<FGenericWindow> MainWindow;

private:

    Bool bTextInputEnabled = false;
};

extern APPCORE_EXPORT TSharedPtr<FGenericApplication> GPlatformApplication;

} // namespace Lumen