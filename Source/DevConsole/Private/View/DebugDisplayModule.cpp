/**
 * @file DebugDisplayModule.cpp
 * @brief The debug display.
 */

#include <View/DebugDisplayModule.hpp>

#include <Services/WindowService.hpp>

#include <UI/OverlayService.hpp>

#include <View/ConsoleStyle.hpp>

/**
 * Private
 */

namespace
{

/** @brief Above the layers a game draws, below the console. */
inline constexpr Lumen::Int32 LayerOrder = 900;

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FDebugDisplayModule::FDebugDisplayModule ( Runtime::FEngineBus &InBus,
                                                              const Runtime::FEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus, DebugDisplayName ), Settings( InConfig, LUMEN_MODULE_NAME ), Theme( Settings->Theme ),
      Canvas( DebugDisplayName )
{
    /* */
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::DevConsole::FDebugDisplayModule::OnStartImpl () noexcept
{
    LUMEN_TRY( Settings.GetStatus() );

    /**
     * INFO: The level comes last: subscribing replays each retained value, and nothing is drawn before a level asks.
     */
    constexpr Runtime::EBusTopicNeed Optional = Runtime::EBusTopicNeed::Optional;
    Subscribe( Topics::Console::ThemeChanged, this, &FDebugDisplayModule::OnThemeChanged, Optional );
    Subscribe( Topics::Window::Metrics, this, &FDebugDisplayModule::OnWindowMetrics, Optional );
    Subscribe( Topics::Debug::Sampled, this, &FDebugDisplayModule::OnSampled, Optional );
    Subscribe( Topics::Debug::DisplayChanged, this, &FDebugDisplayModule::OnDisplayChanged, Optional );
    return {};
}

/* */

void Lumen::DevConsole::FDebugDisplayModule::OnStopImpl () noexcept
{
    Hide();
}

/* */

void Lumen::DevConsole::FDebugDisplayModule::OnDisplayChanged ( const FDebugDisplay &InDisplay ) noexcept
{
    Display = InDisplay;
    Refresh();
}

/* */

void Lumen::DevConsole::FDebugDisplayModule::OnSampled ( const FDebugStats & /** InStats */ ) noexcept
{
    Refresh();
}

/* */

void Lumen::DevConsole::FDebugDisplayModule::OnThemeChanged ( const FConsoleThemeChanged &InTheme ) noexcept
{
    Theme = InTheme.Theme;
    Refresh();
}

/* */

void Lumen::DevConsole::FDebugDisplayModule::OnWindowMetrics ( const FGenericWindowMetrics &InMetrics ) noexcept
{
    Canvas.SetWindow( InMetrics );
    Refresh();
}

/* */

void Lumen::DevConsole::FDebugDisplayModule::Refresh () noexcept
{
    const TVector<FDebugDisplayLine> Lines = ReadLines();
    if ( Lines.empty() )
    {
        Hide();
        return;
    }

    if ( const TOptional<UI::FOverlayFont> Font = Canvas.AcquireFont( *Bus ) )
    {
        Painter.Emplace( *Font );
    }
    if ( not Painter ) [[unlikely]]
    {
        return;
    }

    Send( Topics::Overlay::SubmitLayer,
          UI::FOverlayLayer{ .Name           = FString( DebugDisplayName ),
                             .Order          = LayerOrder,
                             .FontGeneration = Painter->GetFontGeneration(),
                             .Frame          = Painter->Paint( Lines, Canvas.GetExtent(), ResolveConsoleTheme( Theme ) ) } );
    bShown = true;
}

/* */

Lumen::TVector<Lumen::DevConsole::FDebugDisplayLine> Lumen::DevConsole::FDebugDisplayModule::ReadLines () noexcept
{
    if ( Display.Level == 0U or Canvas.GetExtent().Width == 0U )
    {
        return {};
    }

    const FDebugStats Stats = Request( Topics::Debug::GetStats, FDebugStatsQuery{} ).ValueOr( FDebugStats{} );
    const Script::FValue Named =
        Request( Topics::Debug::FindStats, FDebugStatsFilter{ .Names = Display.Names } ).ValueOr( Script::FValue{} );
    return MakeDebugDisplayLines( Stats, Display.Level, Named );
}

/* */

void Lumen::DevConsole::FDebugDisplayModule::Hide () noexcept
{
    if ( bShown )
    {
        Send( Topics::Overlay::RemoveLayer, UI::FOverlayLayerRemoval{ .Name = FString( DebugDisplayName ) } );
        bShown = false;
    }
}

/**
 * Registration
 */

namespace
{

/**
 * INFO: The third plugin of this module, started after the provider whose theme it follows and the overlay it draws in.
 */
const Lumen::Runtime::FEnginePluginRegistrar DebugDisplayRegistrar{
    {
        .Name         = Lumen::DevConsole::DebugDisplayName,
        .Dependencies = LUMEN_MODULE_NAME "," LUMEN_PLUGIN_DEPENDENCIES,
        .Create       = &Lumen::Runtime::CreateEnginePlugin<Lumen::DevConsole::FDebugDisplayModule>,
    },
};

} // namespace
