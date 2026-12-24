/**
 * @file DebugDisplayModule.hpp
 * @brief The debug statistics on screen.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <DevConsoleConfig.hpp>

#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/EnginePlugin.hpp>

#include <Errors/RuntimeError.hpp>

#include <Services/ConsoleService.hpp>
#include <Services/DebugService.hpp>

#include <String/StringView.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <View/DebugDisplayPainter.hpp>
#include <View/ViewCanvas.hpp>

namespace Lumen
{

struct FGenericWindowMetrics;

namespace DevConsole
{

    /** @brief The name of the display among the plugins; it reads its theme from the section of the console. */
    inline constexpr FStringView DebugDisplayName = "DebugDisplay";

    /**
     * @class FDebugDisplayModule
     * @brief Shows what Debug.DisplayInfo asks for, only a client of the Debug service like any script.
     * @details Draws when a sample, the request, the window or the theme changes, never per frame. Hidden, it asks
     *          for nothing and has no layer. It does not need the console open, nor enabled.
     */
    class FDebugDisplayModule final : public Runtime::FEngineModule
    {
    public:

        FDebugDisplayModule ( Runtime::FEngineBus &InBus, const Runtime::FEngineConfig &InConfig ) noexcept;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        void OnDisplayChanged ( const FDebugDisplay &InDisplay ) noexcept;
        void OnSampled ( const FDebugStats &InStats ) noexcept;
        void OnThemeChanged ( const FConsoleThemeChanged &InTheme ) noexcept;
        void OnWindowMetrics ( const FGenericWindowMetrics &InMetrics ) noexcept;

        /** @brief Draws the display again, or hides it when it has nothing to show. */
        void Refresh () noexcept;

        /** @brief What to show now; empty when hidden or without a window. */
        [[nodiscard]] TVector<FDebugDisplayLine> ReadLines () noexcept;

        void Hide () noexcept;

        Runtime::TPluginSettings<FDevConsoleConfig> Settings;
        EConsoleTheme Theme = EConsoleTheme::Mocha;
        FDebugDisplay Display;
        FViewCanvas Canvas;
        TOptional<FDebugDisplayPainter> Painter;
        Bool bShown = false;
    };

} // namespace DevConsole

} // namespace Lumen
