/**
 * @file ConsoleViewModule.hpp
 * @brief The drop-down console on screen.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <DevConsoleConfig.hpp>

#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/EnginePlugin.hpp>

#include <Errors/RuntimeError.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <Services/ConsoleService.hpp>
#include <Services/InputService.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <View/ConsoleCurtain.hpp>
#include <View/ConsoleHistoryBrowser.hpp>
#include <View/ConsoleLineEditor.hpp>
#include <View/ConsolePainter.hpp>
#include <View/ConsoleScrollback.hpp>

namespace Lumen
{

namespace DevConsole
{

    /** @brief The name of the view among the plugins; it reads its settings from the section of the console. */
    inline constexpr FStringView ConsoleViewName = "DevConsoleView";

    /**
     * @class FConsoleViewModule
     * @brief Opens with a key, edits a line, sends it to the console and draws what the console says.
     * @details It only knows the provider through the topics of ConsoleService: the console works the same without it. It
     *          holds the keyboard (Input.Capture) while open, and draws through one overlay layer, submitted when something
     *          changed and removed once closed. Nothing is built before the first opening. Without a font the console stays
     *          headless: the failure is logged once and the view never opens.
     */
    class FConsoleViewModule final : public Runtime::FEngineModule
    {
    public:

        FConsoleViewModule ( Runtime::FEngineBus &InBus, const Runtime::FEngineConfig &InConfig ) noexcept;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        void OnOutput ( const FConsoleOutputLine &InLine ) noexcept;
        void OnClear ( const FConsoleClear &InClear ) noexcept;
        void OnPromptChanged ( const FConsolePrompt &InPrompt ) noexcept;
        void OnToggle ( const FConsoleToggle &InToggle ) noexcept;
        void OnExtent ( const FRenderExtent3D &InExtent ) noexcept;
        void OnKeyDown ( const FInputKeyDown &InKey ) noexcept;
        void OnText ( const FInputText &InText ) noexcept;
        void OnMouseWheel ( const FInputMouseWheel &InWheel ) noexcept;
        void OnFrameUpdate ( const Runtime::FBusFrameTick &InTick ) noexcept;

        void Open () noexcept;
        void Close () noexcept;

        /** @brief Acquires the font and builds the painter; tried once. */
        [[nodiscard]] Bool EnsurePainter () noexcept;

        /** @brief One key of the open console. */
        void HandleKey ( const FInputKeyDown &InKey ) noexcept;

        /** @brief A key held with Control. */
        void HandleShortcut ( EKeys::Type InKey ) noexcept;

        /** @brief Executes the text typed. */
        void Submit () noexcept;

        /** @brief Extends the text before the caret as far as the candidates agree, or lists them when they do not. */
        void CompleteInput () noexcept;

        /** @brief Shows the previous or the next line of the history in place of the text typed. */
        void BrowseHistory ( Bool bInBack ) noexcept;

        void SubmitLayer () noexcept;
        void RemoveLayer () noexcept;

        /** @brief The next frame draws again, with the caret showing. */
        void MarkEdited () noexcept;

        Runtime::TPluginSettings<FDevConsoleConfig> Settings;
        FConsoleScrollback Scrollback;
        FConsoleLineEditor Editor;
        FConsoleHistoryBrowser History;
        FConsoleCurtain Curtain;
        TOptional<FConsolePainter> Painter;
        TVector<FString> Suggestions;
        FString Prompt = FConsolePrompt{}.Text;
        FRenderExtent3D Extent{};
        Float64 BlinkSeconds     = 0.0;
        UInt32 SwallowTextFrames = 0U; /**< How long the text of the key that toggled the console may still come. */
        Bool bPainterFailed      = false;
        Bool bChanged            = false;
        Bool bCaretVisible       = true;
    };

} // namespace DevConsole

} // namespace Lumen
