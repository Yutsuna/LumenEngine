/**
 * @file ModManager.cpp
 * @brief Finds, loads, reloads and unloads mods, and keeps the console's view of them.
 */

#include <Mods/ModManager.hpp>

#include <Algo/Find.hpp>

#include <Filesystem/File.hpp>

#include <Logging/Logger.hpp>

#include <Meta/Reflection.hpp>

#include <Mods/ModDescriptorReader.hpp>
#include <Mods/ModLoadOrder.hpp>
#include <Mods/ModScriptModule.hpp>

#include <Parser/Parser.hpp>

#include <Scripting/ScriptApi.hpp>

#include <String/StringUtils.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogScripting, "Scripting" );

/**
 * Private
 */

namespace
{

/** @brief The placeholder of the mod template that `New` replaces with the name of the mod. */
constexpr Lumen::FStringView TemplateNamePlaceholder = "@ModName@";

Lumen::Script::FScriptError MakeError ( const Lumen::Script::EScriptErrorCode InCode, Lumen::FString InMessage ) noexcept
{
    return Lumen::Script::FScriptError{ .Code = InCode, .Message = std::move( InMessage ) };
}

Lumen::TUnexpected<Lumen::Script::FScriptError> UnknownMod ( const Lumen::FStringView InName ) noexcept
{
    return Lumen::MakeUnexpected( MakeError( Lumen::Script::EScriptErrorCode::UnknownName,
                                             std::format( "no mod named '{}': mod.list shows the installed ones.", InName ) ) );
}

Lumen::Bool ContainsName ( const Lumen::TVector<Lumen::FString> &InNames, const Lumen::FStringView InName ) noexcept
{
    return Lumen::Algo::FindIf( InNames, [InName] ( const Lumen::FString &InOther ) noexcept
    {
        return Lumen::EqualsIgnoreCase( InOther, InName );
    } ) != nullptr;
}

} // namespace

/**
 * Public
 */

Lumen::Scripting::FModManager::FModManager ( Runtime::FEngineBus &InBus,
                                             Filesystem::IFileSystem &InFileSystem,
                                             FScriptLanguageCatalog &InLanguages,
                                             FModManagerSettings InSettings ) noexcept
    : Bus( InBus ), FileSystem( InFileSystem ), Languages( InLanguages ), Settings( std::move( InSettings ) ),
      Watcher( InFileSystem )
{
    bLoadPending = Settings.bLoadOnStart;
}

/* */

void Lumen::Scripting::FModManager::Discover () noexcept
{
    FModDiscovery Found = DiscoverMods( FileSystem, Settings.ModRoots );
    Issues              = std::move( Found.Issues );
    for ( const FModDiscoveryIssue &Issue : Issues )
    {
        LUMEN_LOG_WARNING( LogScripting, "Mod '{}' ignored: {}", Issue.Directory, Issue.Message );
    }

    for ( FDiscoveredMod &Mod : Found.Mods )
    {
        if ( FEntry *const Known = FindEntry( Mod.Descriptor.Name ) )
        {
            /** NOTE: A running mod keeps what it was started with: a reload reads the directory again. */
            if ( not IsRunning( *Known ) )
            {
                Known->Descriptor = std::move( Mod.Descriptor );
                Known->Directory  = std::move( Mod.Directory );
            }
            continue;
        }
        FEntry Entry;
        Entry.Descriptor = std::move( Mod.Descriptor );
        Entry.Directory  = std::move( Mod.Directory );
        Entries.push_back( std::move( Entry ) );
    }
}

/* */

void Lumen::Scripting::FModManager::Tick ( const Float64 InDeltaSeconds ) noexcept
{
    UpdateMods( InDeltaSeconds );

    if ( bLoadPending )
    {
        bLoadPending = false;
        LoadAll();
        return;
    }

    if ( not Settings.bHotReload or Entries.empty() )
    {
        return;
    }
    PollElapsed += InDeltaSeconds;
    if ( PollElapsed < Settings.PollSeconds )
    {
        return;
    }
    PollElapsed = 0.0;
    PollChanges();
}

/* */

Lumen::TVector<Lumen::Scripting::FModSummary> Lumen::Scripting::FModManager::List () const noexcept
{
    TVector<FModSummary> Summaries;
    for ( const FEntry &Entry : Entries )
    {
        FModSummary Summary;
        Summary.Name         = Entry.Descriptor.Name;
        Summary.Version      = Entry.Descriptor.Version;
        Summary.Language     = Entry.Descriptor.Language;
        Summary.Directory    = Entry.Directory.ToString();
        Summary.Problem      = Entry.Problem;
        Summary.Capabilities = Entry.Descriptor.Capabilities;
        Summary.State        = Entry.State;
        Summaries.push_back( std::move( Summary ) );
    }
    return Summaries;
}

/* */

const Lumen::TVector<Lumen::Scripting::FModDiscoveryIssue> &Lumen::Scripting::FModManager::GetIssues () const noexcept
{
    return Issues;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Load ( const FStringView InName ) noexcept
{
    FEntry *const Entry = FindEntry( InName );
    if ( Entry == nullptr )
    {
        return UnknownMod( InName );
    }
    if ( IsRunning( *Entry ) )
    {
        return FString( std::format( "{} is already loaded.", Entry->Descriptor.Name ) );
    }

    LUMEN_TRY( Refresh( *Entry ) );
    LUMEN_TRY( Queue( *Entry ) );
    return FString( std::format( "Loading {}: it starts at the next frame.", Entry->Descriptor.Name ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Unload ( const FStringView InName ) noexcept
{
    FEntry *const Entry = FindEntry( InName );
    if ( Entry == nullptr )
    {
        return UnknownMod( InName );
    }

    /**
     * INFO: A mod needs the mods it depends on: they leave after it, so unloading one unloads its dependents.
     */
    const FString Name             = Entry->Descriptor.Name;
    const TVector<FString> Closure = DependentClosure( { Name } );
    std::erase_if( PendingReload, [&Closure] ( const FString &InPending ) noexcept
    {
        return ContainsName( Closure, InPending );
    } );
    FString Dependents;
    for ( auto Member = Closure.rbegin(); Member != Closure.rend(); ++Member )
    {
        FEntry *const Found = FindEntry( *Member );
        if ( Found == nullptr )
        {
            continue;
        }
        if ( not EqualsIgnoreCase( Found->Descriptor.Name, Name ) )
        {
            Dependents += Dependents.empty() ? "" : ", ";
            Dependents += Found->Descriptor.Name;
        }
        RequestDetach( *Found );
        Found->Problem.clear();
        Found->State = EModState::Unloaded;
        Watcher.Unwatch( Found->Directory );
        if ( EqualsIgnoreCase( AttachedName, Found->Descriptor.Name ) )
        {
            AttachedName.clear();
            PublishAttached();
        }
    }

    if ( Dependents.empty() )
    {
        return FString( std::format( "Unloaded {}.", Name ) );
    }
    return FString( std::format( "Unloaded {} and its dependents: {}.", Name, Dependents ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Reload ( const FStringView InName ) noexcept
{
    const FEntry *const Entry = FindEntry( InName );
    if ( Entry == nullptr )
    {
        return UnknownMod( InName );
    }

    const FString Name              = Entry->Descriptor.Name;
    const TVector<FString> Closure  = DependentClosure( { Name } );
    const TVector<FModFailure> Lost = ReloadSet( Closure );
    if ( not Lost.empty() )
    {
        FString Message;
        for ( const FModFailure &Failure : Lost )
        {
            Message += Message.empty() ? "" : "\n";
            Message += std::format( "{}: {}", Failure.Name, Failure.Error.Message );
        }
        return MakeUnexpected( MakeError( Lost.front().Error.Code, std::move( Message ) ) );
    }

    FString Dependents;
    for ( const FString &Member : Closure )
    {
        if ( not EqualsIgnoreCase( Member, Name ) )
        {
            Dependents += Dependents.empty() ? "" : ", ";
            Dependents += Member;
        }
    }
    if ( Dependents.empty() )
    {
        return FString( std::format( "Reloading {}.", Name ) );
    }
    return FString( std::format( "Reloading {} and its dependents: {}.", Name, Dependents ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::New ( const FStringView InName,
                                                                                  const FStringView InLanguage ) noexcept
{
    if ( not IsValidModName( InName ) )
    {
        return MakeUnexpected( MakeError( Script::EScriptErrorCode::InvalidArguments,
                                          std::format( "'{}' is not a mod name: use letters, digits, '_' and '-'.", InName ) ) );
    }
    if ( Settings.ModRoots.empty() )
    {
        return MakeUnexpected( MakeError( Script::EScriptErrorCode::Unavailable, "no mod root is configured." ) );
    }
    if ( FindEntry( InName ) != nullptr )
    {
        return MakeUnexpected(
            MakeError( Script::EScriptErrorCode::Collision, std::format( "a mod named '{}' is already installed.", InName ) ) );
    }

    const Filesystem::FPath Target = Filesystem::FPath( Settings.ModRoots.front() ) / InName;
    if ( FileSystem.DirectoryExists( Target ) or FileSystem.FileExists( Target ) )
    {
        return MakeUnexpected( MakeError( Script::EScriptErrorCode::Collision, std::format( "'{}' already exists.", Target ) ) );
    }

    const Filesystem::FPath Template( Settings.TemplateDirectory );
    FModDescriptor TemplateDescriptor;
    if ( not FileSystem.DirectoryExists( Template ) or
         not Parser::FromFile( FileSystem, Template / ModDescriptorFile, TemplateDescriptor ) )
    {
        return MakeUnexpected( MakeError( Script::EScriptErrorCode::Unavailable,
                                          std::format( "the mod template '{}' is missing or unreadable.", Template ) ) );
    }
    if ( not InLanguage.empty() and not EqualsIgnoreCase( InLanguage, TemplateDescriptor.Language ) )
    {
        return MakeUnexpected(
            MakeError( Script::EScriptErrorCode::Rejected,
                       std::format( "the mod template is written for {}, not {}.", TemplateDescriptor.Language, InLanguage ) ) );
    }

    /**
     * INFO: Every file of the template is text; the name of the mod replaces its placeholder.
     */
    TVector<Filesystem::FPath> Directories;
    TVector<Filesystem::FPath> Files;
    const auto Listed = FileSystem.ForEachEntry(
        Template, true, [&Directories, &Files] ( const Filesystem::FPath &InEntry, const Bool bInDirectory )
    {
        ( bInDirectory ? Directories : Files ).push_back( InEntry );
        return true;
    } );
    if ( not Listed )
    {
        return MakeUnexpected( MakeError( Script::EScriptErrorCode::Unavailable,
                                          std::format( "the mod template '{}' cannot be listed.", Template ) ) );
    }

    const auto Relative = [&Template] ( const Filesystem::FPath &InPath ) noexcept
    {
        FStringView Text = InPath.ToString();
        Text.remove_prefix( std::min( Text.size(), Template.ToString().size() ) );
        while ( not Text.empty() and Text.front() == '/' )
        {
            Text.remove_prefix( 1U );
        }
        return Text;
    };
    const auto Abandon = [this, &Target] ( FString InMessage ) noexcept
    {
        static_cast<void>( FileSystem.DeleteDirectory( Target, true ) );
        return MakeUnexpected( MakeError( Script::EScriptErrorCode::Unavailable, std::move( InMessage ) ) );
    };

    if ( not FileSystem.CreateDirectories( Target ) )
    {
        return Abandon( std::format( "'{}' cannot be created.", Target ) );
    }
    for ( const Filesystem::FPath &Directory : Directories )
    {
        const Filesystem::FPath Created = Target / Relative( Directory );
        if ( not FileSystem.CreateDirectories( Created ) )
        {
            return Abandon( std::format( "'{}' cannot be created.", Created ) );
        }
    }
    for ( const Filesystem::FPath &File : Files )
    {
        const Filesystem::FPath Destination = Target / Relative( File );
        const auto Text                     = Filesystem::FFile::ReadAllText( FileSystem, File );
        if ( not Text )
        {
            return Abandon( std::format( "'{}' cannot be read.", File ) );
        }
        if ( not Filesystem::FFile::WriteAllText( FileSystem, Destination,
                                                  ReplaceAll( *Text, TemplateNamePlaceholder, InName ) ) )
        {
            return Abandon( std::format( "'{}' cannot be written.", Destination ) );
        }
    }

    Discover();
    FString Message = std::format( "Created {} in {}.", InName, Target );
    auto Loaded     = Load( InName );
    Message += Loaded ? std::format( " {}", *Loaded ) : std::format( " Not loaded: {}", Loaded.Error().Message );
    return Message;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Open ( const FStringView InName ) const noexcept
{
    const FEntry *const Entry = FindEntry( InName );
    if ( Entry == nullptr )
    {
        return UnknownMod( InName );
    }
    return Entry->Directory.ToString();
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Attach ( const FStringView InName ) noexcept
{
    const FEntry *const Entry = FindEntry( InName );
    if ( Entry == nullptr )
    {
        return UnknownMod( InName );
    }
    if ( not IsRunning( *Entry ) )
    {
        return MakeUnexpected(
            MakeError( Script::EScriptErrorCode::Unavailable,
                       std::format( "{} is not running: mod.load {} first.", Entry->Descriptor.Name, Entry->Descriptor.Name ) ) );
    }

    AttachedName = Entry->Descriptor.Name;
    PublishAttached();
    return FString( std::format( "Script now runs in the mod {} ({}).", AttachedName, Entry->Descriptor.Language ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Detach () noexcept
{
    if ( AttachedName.empty() )
    {
        return FString( "No mod is attached." );
    }

    FString Message = std::format( "Detached from the mod {}.", AttachedName );
    AttachedName.clear();
    PublishAttached();
    return Message;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Grant ( const FStringView InName,
                                                                                    const FStringView InPattern ) noexcept
{
    FEntry *const Entry = FindEntry( InName );
    if ( Entry == nullptr )
    {
        return UnknownMod( InName );
    }
    if ( InPattern.empty() )
    {
        return MakeUnexpected(
            MakeError( Script::EScriptErrorCode::InvalidArguments, "a permission pattern is needed, like World.*." ) );
    }

    if ( not ContainsName( Entry->SessionGrants, InPattern ) )
    {
        Entry->SessionGrants.emplace_back( InPattern );
    }
    if ( Entry->Instance )
    {
        Entry->Instance->Api->Grant( FString( InPattern ) );
    }
    return FString( std::format( "{} may now use {} until the engine stops.", Entry->Descriptor.Name, InPattern ) );
}

/* */

Lumen::Scripting::FAttachedMod Lumen::Scripting::FModManager::GetAttached () const noexcept
{
    const FEntry *const Entry = AttachedName.empty() ? nullptr : FindEntry( AttachedName );
    if ( Entry == nullptr )
    {
        return {};
    }
    return FAttachedMod{ .Name = Entry->Descriptor.Name, .Language = Entry->Descriptor.Language };
}

/* */

Lumen::TSharedPtr<const Lumen::Scripting::FScriptApi> Lumen::Scripting::FModManager::GetAttachedApi () const noexcept
{
    const FEntry *const Entry = AttachedName.empty() ? nullptr : FindEntry( AttachedName );
    if ( Entry == nullptr or not Entry->Instance or not Entry->Instance->Context )
    {
        return {};
    }
    return TSharedPtr<const FScriptApi>( Entry->Instance->Api );
}

/* */

Lumen::Scripting::FModExecuteResult Lumen::Scripting::FModManager::Execute ( const FModExecuteRequest &InRequest ) noexcept
{
    const FStringView Target = InRequest.Mod.empty() ? FStringView( AttachedName ) : FStringView( InRequest.Mod );
    if ( Target.empty() )
    {
        return MakeUnexpected( MakeError( Script::EScriptErrorCode::Unavailable, "no mod is attached: mod.attach <Name>." ) );
    }

    FEntry *const Entry = FindEntry( Target );
    if ( Entry == nullptr )
    {
        return MakeUnexpected( MakeError( Script::EScriptErrorCode::UnknownName, std::format( "no mod named '{}'.", Target ) ) );
    }
    if ( not Entry->Instance or not Entry->Instance->Context )
    {
        return MakeUnexpected( MakeError(
            Script::EScriptErrorCode::Unavailable,
            std::format( "the mod {} is not running ({}).", Entry->Descriptor.Name, Meta::EnumName( Entry->State ) ) ) );
    }

    IScriptContext &Context = *Entry->Instance->Context;
    LUMEN_EXPECT( Values, InRequest.bAsExpression ? Context.Evaluate( InRequest.Source, InRequest.ChunkName )
                                                  : Context.Execute( InRequest.Source, InRequest.ChunkName ) );
    return FModExecuteReply{ .Values = std::move( Values ) };
}

/* */

void Lumen::Scripting::FModManager::Shutdown () noexcept
{
    Entries.clear();
    Issues.clear();
    PendingReload.clear();
    AttachedName.clear();
    bLoadPending = false;
}

/* */

void Lumen::Scripting::FModManager::OnModuleAttached ( const FEngineModuleRef &InModule ) noexcept
{
    FEntry *const Entry = FindEntryByModule( InModule.Name );
    if ( Entry == nullptr or Entry->PendingAttaches.empty() )
    {
        return;
    }

    TSharedPtr<FModInstance> Attached = std::move( Entry->PendingAttaches.front() );
    Entry->PendingAttaches.pop();
    if ( Entry->State == EModState::Loading and Attached == Entry->Instance )
    {
        Entry->State = EModState::Loaded;
        Entry->Problem.clear();
        LUMEN_LOG_DISPLAY( LogScripting, "Mod '{}' loaded.", Entry->Descriptor.Name );
    }
}

/* */

void Lumen::Scripting::FModManager::OnModuleDetached ( const FEngineModuleRef &InModule ) noexcept
{
    /**
     * INFO: A detach this manager asked for already moved the entry to Unloaded (or to Loading, for a reload); only a
     *       mod that left on its own is still Loaded here.
     */
    FEntry *const Entry = FindEntryByModule( InModule.Name );
    if ( Entry != nullptr and Entry->State == EModState::Loaded )
    {
        Entry->State = EModState::Unloaded;
        Entry->Instance.Reset();
        LUMEN_LOG_DISPLAY( LogScripting, "Mod '{}' left.", Entry->Descriptor.Name );
    }
}

/* */

void Lumen::Scripting::FModManager::OnModuleAttachFailed ( const FEngineModuleFailure &InFailure ) noexcept
{
    FEntry *const Entry = FindEntryByModule( InFailure.Name );
    if ( Entry == nullptr or Entry->PendingAttaches.empty() )
    {
        return;
    }

    TSharedPtr<FModInstance> Failed = std::move( Entry->PendingAttaches.front() );
    Entry->PendingAttaches.pop();
    if ( Entry->State != EModState::Loading or Failed != Entry->Instance )
    {
        return;
    }

    const FString Name = Entry->Descriptor.Name;
    MarkFailed( *Entry, MakeError( Script::EScriptErrorCode::RuntimeError, InFailure.Error.Message ), true );

    /**
     * INFO: A mod that needs it cannot run without it: whatever was queued or started after it goes too.
     */
    const TVector<FString> Closure = DependentClosure( { Name } );
    for ( auto Dependent = Closure.rbegin(); Dependent != Closure.rend(); ++Dependent )
    {
        FEntry *const Member = FindEntry( *Dependent );
        if ( Member == nullptr or EqualsIgnoreCase( Member->Descriptor.Name, Name ) or not IsRunning( *Member ) )
        {
            continue;
        }
        RequestDetach( *Member );
        MarkFailed(
            *Member,
            MakeError( Script::EScriptErrorCode::RuntimeError, std::format( "depends on '{}', which failed to load.", Name ) ),
            true );
    }
}

/* */

void Lumen::Scripting::FModManager::OnModFailed ( const FModFailure &InFailure ) noexcept
{
    if ( FEntry *const Entry = FindEntry( InFailure.Name ) )
    {
        Entry->Problem = InFailure.Error.Message;
    }
}

/**
 * Private
 */

Lumen::Scripting::FModManager::FEntry *Lumen::Scripting::FModManager::FindEntry ( const FStringView InName ) noexcept
{
    return Algo::FindIf( Entries, [InName] ( const FEntry &InEntry ) noexcept
    {
        return EqualsIgnoreCase( InEntry.Descriptor.Name, InName );
    } );
}

/* */

const Lumen::Scripting::FModManager::FEntry *Lumen::Scripting::FModManager::FindEntry ( const FStringView InName ) const noexcept
{
    return Algo::FindIf( Entries, [InName] ( const FEntry &InEntry ) noexcept
    {
        return EqualsIgnoreCase( InEntry.Descriptor.Name, InName );
    } );
}

/* */

Lumen::Scripting::FModManager::FEntry *
Lumen::Scripting::FModManager::FindEntryByModule ( const FStringView InModuleName ) noexcept
{
    if ( not InModuleName.starts_with( ModModulePrefix ) )
    {
        return nullptr;
    }
    return FindEntry( InModuleName.substr( ModModulePrefix.size() ) );
}

/* */

Lumen::Scripting::FModManager::FEntry *Lumen::Scripting::FModManager::FindEntryOwning ( const Filesystem::FPath &InFile ) noexcept
{
    const FString &File = InFile.ToString();
    for ( FEntry &Entry : Entries )
    {
        const FString &Directory = Entry.Directory.ToString();
        if ( File.starts_with( Directory ) and ( File.size() == Directory.size() or File[Directory.size()] == '/' ) )
        {
            return &Entry;
        }
    }
    return nullptr;
}

/* */

Lumen::Bool Lumen::Scripting::FModManager::IsRunning ( const FEntry &InEntry ) noexcept
{
    return InEntry.State == EModState::Loading or InEntry.State == EModState::Loaded;
}

/* */

Lumen::TVector<Lumen::Scripting::FModDescriptor> Lumen::Scripting::FModManager::Describe () const noexcept
{
    TVector<FModDescriptor> Descriptors;
    Descriptors.reserve( Entries.size() );
    for ( const FEntry &Entry : Entries )
    {
        Descriptors.push_back( Entry.Descriptor );
    }
    return Descriptors;
}

/* */

Lumen::TVector<Lumen::FString> Lumen::Scripting::FModManager::InLoadOrder ( const TVector<FString> &InNames ) const noexcept
{
    const TVector<FModDescriptor> Descriptors = Describe();
    const FModOrder Order                     = OrderMods( Descriptors );

    TVector<FString> Ordered;
    for ( const UInt32 Index : Order.Order )
    {
        if ( ContainsName( InNames, Descriptors[Index].Name ) )
        {
            Ordered.push_back( Descriptors[Index].Name );
        }
    }
    for ( USize Index = 0ULL; Index < Descriptors.size(); ++Index )
    {
        if ( not Order.Refusal[Index].empty() and ContainsName( InNames, Descriptors[Index].Name ) )
        {
            Ordered.push_back( Descriptors[Index].Name );
        }
    }
    return Ordered;
}

/* */

Lumen::TVector<Lumen::FString> Lumen::Scripting::FModManager::DependentClosure ( const TVector<FString> &InRoots ) const noexcept
{
    TVector<FString> Members = InRoots;
    for ( Bool bChanged = true; bChanged; )
    {
        bChanged = false;
        for ( const FEntry &Entry : Entries )
        {
            if ( ContainsName( Members, Entry.Descriptor.Name ) )
            {
                continue;
            }
            for ( const FString &Dependency : Entry.Descriptor.Dependencies )
            {
                if ( ContainsName( Members, Dependency ) )
                {
                    Members.push_back( Entry.Descriptor.Name );
                    bChanged = true;
                    break;
                }
            }
        }
    }
    return InLoadOrder( Members );
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Scripting::FModManager::Refresh ( FEntry &InEntry ) noexcept
{
    auto Read = ReadModDescriptor( FileSystem, InEntry.Directory );
    if ( not Read )
    {
        Script::FScriptError Error = Read.Error();
        MarkFailed( InEntry, Read.Error(), false );
        return MakeUnexpected( std::move( Error ) );
    }
    InEntry.Descriptor = std::move( *Read );
    return {};
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Scripting::FModManager::Queue ( FEntry &InEntry ) noexcept
{
    const FModDescriptor &Descriptor = InEntry.Descriptor;
    const auto Refuse                = [this, &InEntry] ( const Script::EScriptErrorCode InCode, FString InMessage ) noexcept
    {
        Script::FScriptError Error = MakeError( InCode, std::move( InMessage ) );
        MarkFailed( InEntry, Error, false );
        return MakeUnexpected( std::move( Error ) );
    };

    IScriptLanguage *const Language = Languages.FindByName( Descriptor.Language );
    if ( Language == nullptr )
    {
        return Refuse(
            Script::EScriptErrorCode::Unavailable,
            std::format( "no script language named '{}' is registered: script.languages lists them.", Descriptor.Language ) );
    }
    for ( const FString &Dependency : Descriptor.Dependencies )
    {
        const FEntry *const Needed = FindEntry( Dependency );
        if ( Needed == nullptr or not IsRunning( *Needed ) )
        {
            return Refuse( Script::EScriptErrorCode::Unavailable,
                           std::format( "depends on '{}', which is not loaded: load it first.", Dependency ) );
        }
    }

    FScriptPermissions Permissions;
    Permissions.Allow = Descriptor.Capabilities;
    for ( const FString &Grant : InEntry.SessionGrants )
    {
        Permissions.Allow.push_back( Grant );
    }

    const FString ModuleName   = MakeModModuleName( Descriptor.Name );
    TSharedRef<FScriptApi> Api = MakeShared<FScriptApi>( Bus, ModuleName, std::move( Permissions ) );

    FScriptContextDesc ContextDesc;
    ContextDesc.Name       = Descriptor.Name;
    ContextDesc.FileSystem = &FileSystem;
    ContextDesc.SearchRoots.push_back( InEntry.Directory.ToString() );
    if ( not Settings.StdLibraryDirectory.empty() and
         FileSystem.DirectoryExists( Filesystem::FPath( Settings.StdLibraryDirectory ) ) )
    {
        ContextDesc.SearchRoots.push_back( Settings.StdLibraryDirectory );
    }
    ContextDesc.InstructionBudget = Settings.InstructionBudget;
    ContextDesc.MemoryBudgetBytes = static_cast<USize>( Settings.MemoryBudgetBytes );

    TSharedRef<FModInstance> Instance = MakeShared<FModInstance>( Descriptor, InEntry.Directory, FileSystem, *Language,
                                                                  std::move( Api ), std::move( ContextDesc ) );

    FEngineModuleFactory Factory;
    Factory.Name   = ModuleName;
    Factory.Create = [Instance, ModuleName] ( Runtime::FEngineBus &InBus ) noexcept -> TUniquePtr<Runtime::FEngineModule>
    {
        return MakeUnique<FModScriptModule>( InBus, ModuleName, Instance );
    };

    const auto Reply = Bus.Request( Topics::Engine::AttachModule, Factory );
    if ( not Reply )
    {
        return Refuse(
            Script::EScriptErrorCode::Unavailable,
            std::format( "{} has no answer ({}).", Topics::Engine::AttachModule.Name, Meta::EnumName( Reply.Error() ) ) );
    }
    if ( not *Reply )
    {
        return Refuse( Script::EScriptErrorCode::Rejected, Reply->Error().Message );
    }

    InEntry.Instance = Instance;
    InEntry.PendingAttaches.push( Instance );
    InEntry.State = EModState::Loading;
    InEntry.Problem.clear();
    if ( not Watcher.Watch( InEntry.Directory, true ) )
    {
        LUMEN_LOG_WARNING( LogScripting, "Mod '{}': its files cannot be watched, it will not reload by itself.",
                           Descriptor.Name );
    }
    return {};
}

/* */

void Lumen::Scripting::FModManager::RequestDetach ( FEntry &InEntry ) noexcept
{
    if ( IsRunning( InEntry ) )
    {
        if ( InEntry.Instance )
        {
            InEntry.Instance->bCancelled = true;
        }
        const FEngineModuleRef Module{ .Name = MakeModModuleName( InEntry.Descriptor.Name ) };
        if ( not Bus.Send( Topics::Engine::DetachModule, Module ) )
        {
            LUMEN_LOG_WARNING( LogScripting, "Mod '{}' cannot be detached: nothing listens to {}.", InEntry.Descriptor.Name,
                               Topics::Engine::DetachModule.Name );
        }
    }
    InEntry.Instance.Reset();
    InEntry.State = EModState::Unloaded;
}

/* */

Lumen::TVector<Lumen::Scripting::FModFailure> Lumen::Scripting::FModManager::LoadSet ( const TVector<FString> &InNames ) noexcept
{
    TVector<FModFailure> Failures;

    /** NOTE: Read again first: the order depends on the dependencies the files declare now. */
    for ( const FString &Name : InNames )
    {
        FEntry *const Entry = FindEntry( Name );
        if ( Entry == nullptr or IsRunning( *Entry ) )
        {
            continue;
        }
        if ( auto Refreshed = Refresh( *Entry ); not Refreshed )
        {
            FModFailure Failure;
            Failure.Name  = Entry->Descriptor.Name;
            Failure.Error = std::move( Refreshed.Error() );
            Failures.push_back( std::move( Failure ) );
        }
    }

    const TVector<FModDescriptor> Descriptors = Describe();
    const FModOrder Order                     = OrderMods( Descriptors );

    for ( const UInt32 Index : Order.Order )
    {
        FEntry &Entry = Entries[Index];
        if ( not ContainsName( InNames, Entry.Descriptor.Name ) or Entry.State != EModState::Unloaded )
        {
            continue;
        }
        if ( auto Queued = Queue( Entry ); not Queued )
        {
            FModFailure Failure;
            Failure.Name  = Entry.Descriptor.Name;
            Failure.Error = std::move( Queued.Error() );
            Failures.push_back( std::move( Failure ) );
        }
    }

    for ( USize Index = 0ULL; Index < Entries.size(); ++Index )
    {
        FEntry &Entry = Entries[Index];
        if ( Order.Refusal[Index].empty() or not ContainsName( InNames, Entry.Descriptor.Name ) or
             Entry.State != EModState::Unloaded )
        {
            continue;
        }
        FModFailure Failure;
        Failure.Name  = Entry.Descriptor.Name;
        Failure.Error = MakeError( Script::EScriptErrorCode::InvalidArguments, Order.Refusal[Index] );
        MarkFailed( Entry, Failure.Error, false );
        Failures.push_back( std::move( Failure ) );
    }
    return Failures;
}

/* */

Lumen::TVector<Lumen::Scripting::FModFailure>
Lumen::Scripting::FModManager::ReloadSet ( const TVector<FString> &InNames ) noexcept
{
    for ( auto Name = InNames.rbegin(); Name != InNames.rend(); ++Name )
    {
        FEntry *const Entry = FindEntry( *Name );
        if ( Entry == nullptr )
        {
            continue;
        }
        RequestDetach( *Entry );
        Entry->State = EModState::Unloaded;
    }
    return LoadSet( InNames );
}

/* */

void Lumen::Scripting::FModManager::Report ( const TVector<FModFailure> &InFailures ) noexcept
{
    for ( const FModFailure &Failure : InFailures )
    {
        LUMEN_LOG_ERROR( LogScripting, "Mod '{}': {}", Failure.Name, Failure.Error.Message );
        Bus.Publish( Topics::Scripting::ModFailed, Failure );
    }
}

/* */

void Lumen::Scripting::FModManager::UpdateMods ( const Float64 InDeltaSeconds ) noexcept
{
    /**
     * INFO: One frame subscription for every mod: bus topics hold a fixed number of subscribers, and the number of
     *       mods is the user's. A hook may queue a load or a reload that grows Entries, so iterate a snapshot of
     *       the live instances.
     */
    TVector<TSharedPtr<FModInstance>> Instances;
    for ( const FEntry &Entry : Entries )
    {
        if ( Entry.State == EModState::Loaded and Entry.Instance )
        {
            Instances.push_back( Entry.Instance );
        }
    }

    TVector<FModFailure> Failures;
    for ( const TSharedPtr<FModInstance> &Instance : Instances )
    {
        if ( Instance->bUpdateDisabled or not Instance->Context or not Instance->Context->HasHook( "OnUpdate" ) )
        {
            continue;
        }

        const Script::FValue DeltaTime = Script::FValue::MakeFloat( InDeltaSeconds );
        auto Updated                   = Instance->Context->CallHook( "OnUpdate", TSpan<const Script::FValue>( &DeltaTime, 1U ) );
        if ( not Updated )
        {
            /** NOTE: Once, not every frame: a failing update would otherwise flood the log and the console. */
            Instance->bUpdateDisabled = true;
            Failures.push_back( FModFailure{ .Name = Instance->Descriptor.Name, .Error = std::move( Updated.Error() ) } );
        }
    }
    Report( Failures );
}

/* */

void Lumen::Scripting::FModManager::LoadAll () noexcept
{
    TVector<FString> Names;
    for ( const FEntry &Entry : Entries )
    {
        if ( Entry.State == EModState::Unloaded )
        {
            Names.push_back( Entry.Descriptor.Name );
        }
    }
    if ( Names.empty() )
    {
        return;
    }

    LUMEN_LOG_DISPLAY( LogScripting, "Loading {} mod(s).", Names.size() );
    Report( LoadSet( InLoadOrder( Names ) ) );
}

/* */

void Lumen::Scripting::FModManager::PollChanges () noexcept
{
    TVector<Filesystem::FFileChange> Changes;
    Watcher.Poll( Changes );

    /**
     * INFO: An editor writes a file in several steps. A change is acted on at the first scan that finds nothing new,
     *       so the mod is never read half written.
     */
    if ( not Changes.empty() )
    {
        for ( const Filesystem::FFileChange &Change : Changes )
        {
            const FEntry *const Owner = FindEntryOwning( Change.Path );
            if ( Owner != nullptr and Owner->Descriptor.bHotReload and Owner->State != EModState::Unloaded and
                 not ContainsName( PendingReload, Owner->Descriptor.Name ) )
            {
                PendingReload.push_back( Owner->Descriptor.Name );
            }
        }
        return;
    }
    if ( PendingReload.empty() )
    {
        return;
    }

    const TVector<FString> Closure = DependentClosure( PendingReload );
    PendingReload.clear();
    LUMEN_LOG_DISPLAY( LogScripting, "Files changed: reloading {} mod(s).", Closure.size() );
    Report( ReloadSet( Closure ) );
}

/* */

void Lumen::Scripting::FModManager::MarkFailed ( FEntry &InEntry, Script::FScriptError InError, const Bool bInPublish ) noexcept
{
    InEntry.State   = EModState::Failed;
    InEntry.Problem = InError.Message;
    InEntry.Instance.Reset();
    if ( bInPublish )
    {
        FModFailure Failure;
        Failure.Name  = InEntry.Descriptor.Name;
        Failure.Error = std::move( InError );
        Report( { std::move( Failure ) } );
    }
}

/* */

void Lumen::Scripting::FModManager::PublishAttached () noexcept
{
    FAttachedMod State;
    State.Name = AttachedName;
    if ( const FEntry *const Entry = FindEntry( AttachedName ); Entry != nullptr and not AttachedName.empty() )
    {
        State.Language = Entry->Descriptor.Language;
    }
    Bus.Publish( Topics::Scripting::AttachedModChanged, State );
}
