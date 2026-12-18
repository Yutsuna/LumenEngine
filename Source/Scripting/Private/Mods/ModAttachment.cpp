/**
 * @file ModAttachment.cpp
 * @brief The mod the console runs script in.
 */

#include <Mods/ModAttachment.hpp>

#include <Scripting/ModService.hpp>

#include <format>

/**
 * Public
 */

Lumen::Scripting::FModAttachment::FModAttachment ( Runtime::FEngineBus &InBus, FModCatalog &InCatalog ) noexcept
    : Bus( InBus ), Catalog( InCatalog )
{
    /* */
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModAttachment::Attach ( const FStringView InName ) noexcept
{
    LUMEN_EXPECT( Mod, Catalog.Require( InName ) );
    if ( not Mod->IsRunning() )
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::Unavailable,
            std::format( "{} is not running: mod.load {} first.", Mod->Descriptor.Name, Mod->Descriptor.Name ) );
    }

    Name = Mod->Descriptor.Name;
    Publish();
    return FString( std::format( "Script now runs in the mod {} ({}).", Name, Mod->Descriptor.Language ) );
}

/* */

Lumen::FString Lumen::Scripting::FModAttachment::Detach () noexcept
{
    if ( Name.empty() )
    {
        return "No mod is attached.";
    }
    const FString Message = std::format( "Detached from the mod {}.", Name );
    Name.clear();
    Publish();
    return Message;
}

/* */

void Lumen::Scripting::FModAttachment::OnUnloaded ( const TSpan<const FString> InNames ) noexcept
{
    if ( not Name.empty() and ContainsModName( InNames, Name ) )
    {
        Detach();
    }
}

/* */

const Lumen::Scripting::FModEntry *Lumen::Scripting::FModAttachment::Get () const noexcept
{
    return Name.empty() ? nullptr : Catalog.Find( Name );
}

/**
 * Private
 */

void Lumen::Scripting::FModAttachment::Publish () const noexcept
{
    const FModEntry *const Mod = Get();
    Bus.Publish( Topics::Scripting::AttachedModChanged,
                 Mod != nullptr ? FAttachedMod{ .Name = Mod->Descriptor.Name, .Language = Mod->Descriptor.Language }
                                : FAttachedMod{} );
}
