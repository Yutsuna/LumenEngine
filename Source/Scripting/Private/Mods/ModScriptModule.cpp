/**
 * @file ModScriptModule.cpp
 * @brief The engine module a loaded mod runs as.
 */

#include <Mods/ModScriptModule.hpp>

#include <Filesystem/File.hpp>

#include <Logging/Logger.hpp>

#include <Memory/Span.hpp>

#include <Scripting/ModService.hpp>

#include <String/StringUtils.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogScripting, "Scripting" );

/**
 * Private
 */

namespace
{

/** NOTE: The message does not repeat the mod name: the engine and the manager already say which module failed. */
Lumen::Runtime::TRuntimeResult<void> StartFailure ( const Lumen::Script::FScriptError &InError ) noexcept
{
    return Lumen::Runtime::RuntimeFailure( Lumen::Runtime::ERuntimeStage::Init, Lumen::Runtime::ERuntimeErrorCode::InvalidState,
                                           InError.Message );
}

} // namespace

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
    auto Created = Instance->Language.CreateContext( Instance->ContextDesc );
    if ( not Created )
    {
        return StartFailure( Created.Error() );
    }
    Instance->Context = std::move( *Created );

    /**
     * INFO: Any failure from here on drops the context at once: a module that did not start is destroyed with nothing
     *       to stop, and its script must not keep running through whatever it already subscribed to.
     */
    auto Installed = Instance->Context->InstallApi( Instance->Api );
    if ( not Installed )
    {
        Instance->Context.Reset();
        return StartFailure( Installed.Error() );
    }

    auto Ran = RunEntry();
    if ( not Ran )
    {
        Instance->Context.Reset();
        return StartFailure( Ran.Error() );
    }

    if ( Instance->Context->HasHook( "OnLoad" ) )
    {
        auto Loaded = Instance->Context->CallHook( "OnLoad", {} );
        if ( not Loaded )
        {
            Instance->Context.Reset();
            return StartFailure( Loaded.Error() );
        }
    }
    return {};
}

/* */

void Lumen::Scripting::FModScriptModule::OnStopImpl () noexcept
{
    if ( not Instance->Context )
    {
        return;
    }

    if ( Instance->Context->HasHook( "OnUnload" ) )
    {
        auto Unloaded = Instance->Context->CallHook( "OnUnload", {} );
        if ( not Unloaded )
        {
            LUMEN_LOG_WARNING( LogScripting, "Mod '{}': OnUnload failed: {}", Instance->Descriptor.Name,
                               Unloaded.Error().Message );
        }
    }

    /** INFO: Destroying the context frees what the script holds: objects, closures and its subscriptions. */
    Instance->Context.Reset();
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Scripting::FModScriptModule::RunEntry () noexcept
{
    const FModDescriptor &Descriptor = Instance->Descriptor;
    for ( const FStringView Extension : Instance->Language.GetExtensions() )
    {
        const Filesystem::FPath Entry = Instance->Directory / ( Descriptor.Entry + FString( Extension ) );
        if ( not Instance->FileSystem.FileExists( Entry ) )
        {
            continue;
        }

        auto Source = Filesystem::FFile::ReadAllText( Instance->FileSystem, Entry );
        if ( not Source )
        {
            return MakeUnexpected( Script::FScriptError{ .Code    = Script::EScriptErrorCode::Unavailable,
                                                         .Message = std::format( "'{}' cannot be read.", Entry ) } );
        }
        auto Results = Instance->Context->Execute( *Source, Entry.ToString() );
        if ( not Results )
        {
            return MakeUnexpected( std::move( Results.Error() ) );
        }
        return {};
    }

    return MakeUnexpected(
        Script::FScriptError{ .Code    = Script::EScriptErrorCode::UnknownName,
                              .Message = std::format( "no entry script '{}' for the language {} in '{}'.", Descriptor.Entry,
                                                      Instance->Language.GetName(), Instance->Directory ) } );
}
