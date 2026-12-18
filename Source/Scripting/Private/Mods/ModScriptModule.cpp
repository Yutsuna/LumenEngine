/**
 * @file ModScriptModule.cpp
 * @brief The engine module a loaded mod runs as.
 */

#include <Mods/ModScriptModule.hpp>

#include <Filesystem/File.hpp>

#include <Logging/Logger.hpp>

#include <Scripting/ModService.hpp>

#include <String/StringUtils.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogModScript, "Mods" );

/**
 * Public
 */

Lumen::Scripting::FModScriptModule::FModScriptModule ( Runtime::FEngineBus &InBus,
                                                       const FStringView InModuleName,
                                                       TSharedRef<FModInstance> InInstance ) noexcept
    : FEngineModule( InBus, InModuleName ), Instance( std::move( InInstance ) )
{
    /* */
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::Scripting::FModScriptModule::OnStartImpl () noexcept
{
    Script::TScriptResult<void> Started = Start();
    if ( not Started )
    {
        /**
         * INFO: A module that did not start is destroyed with nothing to stop: its script must not keep running through
         *       whatever it already subscribed to or registered. The engine and the loader name the mod, not the message.
         */
        DropContext();
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidState,
                                        std::move( Started ).Error().Message );
    }
    return {};
}

/* */

void Lumen::Scripting::FModScriptModule::OnStopImpl () noexcept
{
    if ( Instance->Context and Instance->Context->HasHook( "OnUnload" ) )
    {
        if ( const auto Unloaded = Instance->Context->CallHook( "OnUnload", {} ); not Unloaded )
        {
            LUMEN_LOG_WARNING( LogModScript, "Mod '{}': OnUnload failed: {}", Instance->Descriptor.Name,
                               Unloaded.Error().Message );
        }
    }
    DropContext();
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Scripting::FModScriptModule::Start () noexcept
{
    if ( Instance->bCancelled )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Rejected, "load was cancelled before the mod started." );
    }

    LUMEN_EXPECT_INTO( Instance->Context, Instance->Plan.Create() );
    LUMEN_TRY( RunEntry() );
    if ( Instance->Context->HasHook( "OnLoad" ) )
    {
        LUMEN_TRY( Instance->Context->CallHook( "OnLoad", {} ) );
    }
    return {};
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Scripting::FModScriptModule::RunEntry () noexcept
{
    const FModDescriptor &Descriptor    = Instance->Descriptor;
    Filesystem::IFileSystem &FileSystem = *Instance->Plan.Desc.FileSystem;
    for ( const FStringView Extension : Instance->Plan.Language.GetExtensions() )
    {
        const Filesystem::FPath Entry = Instance->Directory / ( Descriptor.Entry + FString( Extension ) );
        if ( not FileSystem.FileExists( Entry ) )
        {
            continue;
        }

        auto Source = Filesystem::FFile::ReadAllText( FileSystem, Entry );
        if ( not Source )
        {
            return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable,
                                              std::format( "'{}' cannot be read.", Entry ) );
        }
        LUMEN_TRY( Instance->Context->Execute( *Source, Entry.ToString() ) );
        return {};
    }

    return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                      std::format( "no entry script '{}' for the language {} in '{}'.", Descriptor.Entry,
                                                   Instance->Plan.Language.GetName(), Instance->Directory ) );
}

/* */

void Lumen::Scripting::FModScriptModule::DropContext () noexcept
{
    Instance->Plan.Api->ReleaseRegistrations();
    Instance->Context.Reset();
}
