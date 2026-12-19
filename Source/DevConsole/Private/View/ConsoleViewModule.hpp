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

#include <View/ConsoleCompletionBrowser.hpp>
#include <View/ConsoleCurtain.hpp>
#include <View/ConsoleHistoryBrowser.hpp>
#include <View/ConsoleLineEditor.hpp>
#include <View/ConsolePainter.hpp>
#include <View/ConsoleScrollback.hpp>

namespace Lumen
{

struct FGenericWindowMetrics;

namespace DevConsole
{

    /** @brief The name of the view among the plugins; it reads its settings from the section of the console. */
    inline constexpr FStringView ConsoleViewName = "DevConsoleView";

    /**
     * @class FConsoleViewModule
     * @brief Opens with a key, edits a line, sends it to the console and draws what the console says.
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
        void OnThemeChanged ( const FConsoleThemeChanged &InTheme ) noexcept;
        void OnToggle ( const FConsoleToggle &InToggle ) noexcept;
        void OnWindowMetrics ( const FGenericWindowMetrics &InMetrics ) noexcept;
        void OnKeyDown ( const FInputKeyDown &InKey ) noexcept;
        void OnText ( const FInputText &InText ) noexcept;
        void OnMouseWheel ( const FInputMouseWheel &InWheel ) noexcept;
        void OnFrameUpdate ( const Runtime::FBusFrameTick &InTick ) noexcept;

        void Open () noexcept;
        void Close () noexcept;

        /** @brief Acquires the font and builds the painter when absent or at another content scale. */
        [[nodiscard]] Bool EnsurePainter () noexcept;
        [[nodiscard]] TOptional<FConsolePainter> BuildPainter () noexcept;

        /** @brief One key of the open console. */
        void HandleKey ( const FInputKeyDown &InKey ) noexcept;

        /** @brief A key held with Control. */
        void HandleShortcut ( EKeys::Type InKey ) noexcept;

        /** @brief Executes the text typed. */
        void Submit () noexcept;

        /** @brief Extends the text before the caret, lists the candidates, then walks through them. */
        void CompleteInput ( Bool bInBack ) noexcept;

        /** @brief Shows the previous or the next line of the history in place of the text typed. */
        void BrowseHistory ( Bool bInBack ) noexcept;

        void SubmitLayer () noexcept;
        void RemoveLayer () noexcept;

        /** @brief The next frame draws again, with the caret showing. */
        void MarkEdited () noexcept;

        Runtime::TPluginSettings<FDevConsoleConfig> Settings;
        EConsoleTheme Theme = EConsoleTheme::Mocha;
        FConsoleScrollback Scrollback;
        FConsoleLineEditor Editor;
        FConsoleHistoryBrowser History;
        FConsoleCurtain Curtain;
        TOptional<FConsolePainter> Painter;
        FConsoleCompletionBrowser Completion;
        FString Prompt = FConsolePrompt{}.Text;
        FRenderExtent3D Extent{};
        Float64 BlinkSeconds     = 0.0;
        Float32 ContentScale     = 1.0F;
        Float32 PainterScale     = 1.0F;
        UInt32 SwallowTextFrames = 0U; /**< How long the text of the key that toggled the console may still come. */
        Bool bPainterFailed      = false;
        Bool bChanged            = false;
        Bool bCaretVisible       = true;
    };

} // namespace DevConsole

} // namespace Lumen
