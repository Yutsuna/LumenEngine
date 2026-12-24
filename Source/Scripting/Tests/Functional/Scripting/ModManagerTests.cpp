/**
 * @file ModManagerTests.cpp
 * @brief Mod services on a real headless engine with an in-memory script filesystem.
 */

#include <Filesystem/File.hpp>
#include <Filesystem/MemoryFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <ScriptingModule.hpp>

#include <Engine/EngineRuntime.hpp>

#include <Scripting/ModService.hpp>
#include <Scripting/ReplService.hpp>

#include <Tests/UnitTest.hpp>

#include "FakeLanguage.hpp"
#include "ScriptingTestModules.hpp"
#include "TestProvider.hpp"

#include <exception>

namespace Lumen
{

namespace
{

    [[nodiscard]] Bool Contains ( const FString &InText, const FStringView InPart ) noexcept
    {
        return InText.find( InPart ) != FString::npos;
    }

    [[nodiscard]] FString ModToml ( const FStringView InName,
                                    const FStringView InDependencies = "[]",
                                    const FStringView InCapabilities = "[\"Tests.*\"]" )
    {
        FString Text = "Name = \"";
        Text += InName;
        Text += "\"\nLanguage = \"Fake\"\nDependencies = ";
        Text += InDependencies;
        Text += "\nCapabilities = ";
        Text += InCapabilities;
        Text += "\n";
        return Text;
    }

    [[nodiscard]] FString NoteScript ( const FStringView InText )
    {
        FString Text = "Tests.Note {\"Text\":\"";
        Text += InText;
        Text += "\"}";
        return Text;
    }

    void AddMod ( Filesystem::FMemoryFileSystem &InFiles,
                  const FStringView InName,
                  const FStringView InScript,
                  const FStringView InDependencies = "[]",
                  const FStringView InCapabilities = "[\"Tests.*\"]" )
    {
        FString Directory = "Mods/";
        Directory += InName;
        LUMEN_CHECK_HAS_VALUE( InFiles.AddFile( Directory + "/mod.toml", ModToml( InName, InDependencies, InCapabilities ) ) );
        LUMEN_CHECK_HAS_VALUE( InFiles.AddFile( Directory + "/Main.fake", InScript ) );
    }

    [[nodiscard]] Runtime::FEngineConfig
    MakeModConfig ( const UInt64 InMaxFrames, const Bool bInLoadMods = true, const FStringView InBase = {} )
    {
        Runtime::FEngineConfig Config;
        Config.RuntimeConfig.bHeadless      = true;
        Config.RuntimeConfig.MaxFrames      = InMaxFrames;
        Config.RenderingConfig.MaxFrameRate = 0U;

        Parser::FParserValue Roots = Parser::FParserValue::MakeArray();
        Roots.Items.push_back( Parser::FParserValue::MakeString( FString( InBase ) + "Mods" ) );
        Config.PluginConfigs = Parser::FParserValue::MakeObject();
        LUMEN_CHECK_HAS_VALUE( Parser::AssignPath( Config.PluginConfigs, "Scripting.ModRoots", std::move( Roots ) ) );
        LUMEN_CHECK_HAS_VALUE( Parser::AssignPath( Config.PluginConfigs, "Scripting.ModTemplateDirectory",
                                                   Parser::FParserValue::MakeString( FString( InBase ) + "Template" ) ) );
        LUMEN_CHECK_HAS_VALUE(
            Parser::AssignPath( Config.PluginConfigs, "Scripting.ModPollSeconds", Parser::FParserValue::MakeFloat( 0.0 ) ) );
        LUMEN_CHECK_HAS_VALUE(
            Parser::AssignPath( Config.PluginConfigs, "Scripting.bLoadMods", Parser::FParserValue::MakeBool( bInLoadMods ) ) );
        return Config;
    }

    [[nodiscard]] Scripting::FScriptExecuteRequest Chunk ( const FStringView InSource, const FStringView InMod = {} )
    {
        return Scripting::FScriptExecuteRequest{
            .Mod = FString( InMod ), .Source = FString( InSource ), .ChunkName = "console", .bAsExpression = true };
    }

    template <typename TRequest, typename TReply>
    [[nodiscard]] Script::TScriptResult<TReply>
    Call ( Runtime::FEngineBus &InBus,
           const Runtime::TBusRequestTopic<TRequest, Script::TScriptResult<TReply>> &InTopic,
           const TRequest &InRequest )
    {
        auto Transport = InBus.Request( InTopic, InRequest );
        LUMEN_CHECK_HAS_VALUE( Transport );
        return std::move( *Transport );
    }

    struct FModEngine
    {
        explicit FModEngine ( const UInt64 InMaxFrames,
                              const Bool bInLoadMods                = true,
                              Filesystem::IFileSystem *const InDisk = nullptr,
                              const FStringView InBase              = {} )
            : Engine( MakeModConfig( InMaxFrames, bInLoadMods, InBase ) )
        {
            Runtime::FEngineBus &Bus = Engine.GetBus();
            LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<Scripting::FScriptingModule>(
                Bus, MakeModConfig( InMaxFrames, bInLoadMods, InBase ),
                InDisk != nullptr ? *InDisk : static_cast<Filesystem::IFileSystem &>( Files ) ) ) );
            Provider = new Tests::FProviderModule( Bus );
            LUMEN_CHECK_HAS_VALUE( Engine.AddModule( TUniquePtr<Runtime::FEngineModule>( Provider ) ) );
            Host = new Tests::FLanguageHost( Bus, "ScriptingFake", Language );
            LUMEN_CHECK_HAS_VALUE( Engine.AddModule( TUniquePtr<Runtime::FEngineModule>( Host ) ) );
        }

        void Run ( TFunction<void( UInt32 InFrame )> InStep )
        {
            Step                       = std::move( InStep );
            Runtime::FEngineBus &Bus   = Engine.GetBus();
            const FSubscription Update = Bus.Subscribe<&FModEngine::OnUpdate>( Topics::Frame::Update, this, "Driver" );
            const FSubscription OnAttach =
                Bus.Subscribe<&FModEngine::OnAttached>( Topics::Engine::ModuleAttached, this, "Driver" );
            const FSubscription OnDetach =
                Bus.Subscribe<&FModEngine::OnDetached>( Topics::Engine::ModuleDetached, this, "Driver" );
            const FSubscription Failed = Bus.Subscribe<&FModEngine::OnFailed>( Topics::Scripting::ModFailed, this, "Driver" );
            const auto Ran             = Engine.Run();
            if ( Assertion )
            {
                std::rethrow_exception( Assertion );
            }
            LUMEN_CHECK_MSG( static_cast<Bool>( Ran ), Ran ? "" : Ran.Error().Message.c_str() );
        }

        [[nodiscard]] Scripting::FModList List ()
        {
            return Engine.GetBus().Request( Topics::Mod::List, Scripting::FModEmptyQuery{} ).ValueOr( Scripting::FModList{} );
        }

        [[nodiscard]] TOptional<Scripting::FModInfo> Find ( const FStringView InName )
        {
            const Scripting::FModList Mods = List();
            for ( const Scripting::FModInfo &Mod : Mods.Mods )
            {
                if ( EqualsIgnoreCase( Mod.Name, InName ) )
                {
                    return TOptional<Scripting::FModInfo>( Mod );
                }
            }
            return {};
        }

        void CheckState ( const FStringView InName, const Scripting::EModState InState )
        {
            const auto Mod = Find( InName );
            LUMEN_CHECK_TRUE( Mod.HasValue() );
            if ( Mod )
            {
                LUMEN_CHECK_EQ( static_cast<UInt8>( Mod->State ), static_cast<UInt8>( InState ) );
            }
        }

        [[nodiscard]] Scripting::FScriptExecuteResult Evaluate ( const FStringView InSource, const FStringView InMod = {} )
        {
            auto Reply = Engine.GetBus().Request( Topics::Scripting::Execute, Chunk( InSource, InMod ) );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return Reply ? std::move( *Reply ) : Scripting::FScriptExecuteReply{};
        }

        [[nodiscard]] Script::TScriptResult<Scripting::FModOperation> Load ( const FStringView InName )
        {
            return Call( Engine.GetBus(), Topics::Mod::Load, Scripting::FModNameRequest{ .Name = FString( InName ) } );
        }
        [[nodiscard]] Script::TScriptResult<Scripting::FModOperation> Unload ( const FStringView InName )
        {
            return Call( Engine.GetBus(), Topics::Mod::Unload, Scripting::FModNameRequest{ .Name = FString( InName ) } );
        }
        [[nodiscard]] Script::TScriptResult<Scripting::FModOperation> Reload ( const FStringView InName )
        {
            return Call( Engine.GetBus(), Topics::Mod::Reload, Scripting::FModNameRequest{ .Name = FString( InName ) } );
        }
        [[nodiscard]] Script::TScriptResult<Scripting::FModOperation> New ( const FStringView InName,
                                                                            const FStringView InLanguage = {} )
        {
            return Call( Engine.GetBus(), Topics::Mod::New,
                         Scripting::FModNewRequest{ .Name = FString( InName ), .Language = FString( InLanguage ) } );
        }
        [[nodiscard]] Script::TScriptResult<Scripting::FModDirectory> Directory ( const FStringView InName )
        {
            return Call( Engine.GetBus(), Topics::Mod::GetDirectory, Scripting::FModNameRequest{ .Name = FString( InName ) } );
        }
        [[nodiscard]] Script::TScriptResult<Scripting::FAttachedMod> Attach ( const FStringView InName )
        {
            return Call( Engine.GetBus(), Topics::Mod::Attach, Scripting::FModNameRequest{ .Name = FString( InName ) } );
        }
        [[nodiscard]] Script::TScriptResult<Scripting::FAttachedMod> Detach ()
        {
            return Call( Engine.GetBus(), Topics::Mod::Detach, Scripting::FModEmptyQuery{} );
        }
        [[nodiscard]] Script::TScriptResult<void> Grant ( const FStringView InName, const FStringView InPattern )
        {
            return Call( Engine.GetBus(), Topics::Mod::Grant,
                         Scripting::FModGrantRequest{ .Name = FString( InName ), .Pattern = FString( InPattern ) } );
        }
        [[nodiscard]] FString Prompt ()
        {
            return Engine.GetBus()
                .Request( Topics::Scripting::GetPrompt, Scripting::FScriptEmptyQuery{} )
                .ValueOr( Scripting::FScriptPrompt{} )
                .Text;
        }

        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            try
            {
                Capture();
                Step( ++Frame );
                Capture();
            }
            catch ( ... )
            {
                Assertion = std::current_exception();
                Engine.RequestExit();
            }
        }
        void Capture () noexcept
        {
            LastNote = Provider->LastNote;
        }
        void OnAttached ( const FEngineModuleRef &InModule ) noexcept
        {
            Attached.push_back( InModule.Name );
        }
        void OnDetached ( const FEngineModuleRef &InModule ) noexcept
        {
            Detached.push_back( InModule.Name );
        }
        void OnFailed ( const Scripting::FModFailure &InFailure ) noexcept
        {
            Failures.push_back( InFailure.Name + ": " + InFailure.Error.Message );
        }

        Tests::FPluginScope Plugins;
        Filesystem::FMemoryFileSystem Files;
        Runtime::FEngineRuntime Engine;
        Tests::FFakeLanguage Language{ "Fake", ".fake" };
        Tests::FProviderModule *Provider = nullptr;
        Tests::FLanguageHost *Host       = nullptr;

        FString LastNote;
        TFunction<void( UInt32 )> Step;
        UInt32 Frame = 0U;
        TVector<FString> Attached;
        TVector<FString> Detached;
        TVector<FString> Failures;
        std::exception_ptr Assertion;
    };

} // namespace

LUMEN_TEST( ModManager, LoadsTheInstalledModsAtTheFirstFrameDependenciesFirst )
{
    FModEngine World( 5ULL );
    AddMod( World.Files, "Addon", NoteScript( "addon" ), "[\"Base\"]" );
    AddMod( World.Files, "Base", NoteScript( "base" ) );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 4U )
        {
            World.CheckState( "Base", Scripting::EModState::Loaded );
            World.CheckState( "Addon", Scripting::EModState::Loaded );
            const auto Base = World.Find( "Base" );
            LUMEN_CHECK_TRUE( Base.HasValue() );
            LUMEN_CHECK_EQ( Base->Permissions[0], FString( "Tests.*" ) );
        }
    } );

    LUMEN_CHECK_EQ( World.Attached.size(), 2ULL );
    LUMEN_CHECK_EQ( World.Attached[0], FString( "Mod.Base" ) );
    LUMEN_CHECK_EQ( World.Attached[1], FString( "Mod.Addon" ) );
    LUMEN_CHECK_EQ( World.Language.Log.Calls[0], FString( "exec " ) + NoteScript( "base" ) );
    LUMEN_CHECK_EQ( World.Language.Log.Calls[1], FString( "hook OnLoad" ) );
    LUMEN_CHECK_EQ( World.LastNote, FString( "addon" ) );
    LUMEN_CHECK_TRUE( World.Failures.empty() );
}

LUMEN_TEST( ModManager, AModThatCannotLoadDoesNotStopTheOthersAndIsReported )
{
    FModEngine World( 5ULL );
    AddMod( World.Files, "Broken", "fail now" );
    AddMod( World.Files, "Child", NoteScript( "child" ), "[\"Broken\"]" );
    AddMod( World.Files, "Ghosted", NoteScript( "ghost" ), "[\"Nobody\"]" );
    AddMod( World.Files, "Good", NoteScript( "good" ) );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 4U )
        {
            World.CheckState( "Good", Scripting::EModState::Loaded );
            World.CheckState( "Broken", Scripting::EModState::Failed );
            World.CheckState( "Child", Scripting::EModState::Failed );
            World.CheckState( "Ghosted", Scripting::EModState::Failed );
            LUMEN_CHECK_TRUE( Contains( World.Find( "Broken" )->Problem, "script failed" ) );
            LUMEN_CHECK_TRUE( Contains( World.Find( "Ghosted" )->Problem, "'Nobody', which is not installed" ) );
        }
    } );

    LUMEN_CHECK_EQ( World.LastNote, FString( "good" ) );
    LUMEN_CHECK_EQ( World.Failures.size(), 3ULL );
    LUMEN_CHECK_TRUE( Contains( World.Failures[0], "Ghosted" ) );
    LUMEN_CHECK_TRUE( Contains( World.Failures[1], "Broken: " ) );
    LUMEN_CHECK_TRUE( Contains( World.Failures[2], "Child: depends on 'Broken', which failed to load" ) );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Broken" ), 1U );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Child" ), 0U );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "exec " + NoteScript( "child" ) ), 0U );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "hook OnLoad" ), 1U );
    LUMEN_CHECK_EQ( World.Language.CreatedContexts, 2U );
}

LUMEN_TEST( ModManager, ChangingAFileReloadsTheModAndItsDependentsOnly )
{
    FModEngine World( 10ULL );
    AddMod( World.Files, "Base", NoteScript( "base" ) );
    AddMod( World.Files, "Addon", NoteScript( "addon" ), "[\"Base\"]" );
    AddMod( World.Files, "Alone", NoteScript( "alone" ) );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 5U )
        {
            LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Base" ), 0U );
            LUMEN_CHECK_HAS_VALUE( World.Files.AddFile( "Mods/Base/Main.fake", NoteScript( "base v2" ) ) );
        }
    } );

    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Base" ), 2U );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Addon" ), 2U );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Alone" ), 1U );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "exec " + NoteScript( "base v2" ) ), 1U );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "exec " + NoteScript( "alone" ) ), 1U );
    LUMEN_CHECK_EQ( World.Attached.size(), 5ULL );
    LUMEN_CHECK_TRUE( World.Failures.empty() );
}

LUMEN_TEST( ModManager, AReloadThatBreaksTheModLeavesItFailedUntilTheFileIsFixed )
{
    FModEngine World( 14ULL );
    AddMod( World.Files, "Fragile", NoteScript( "one" ) );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 4U )
        {
            LUMEN_CHECK_HAS_VALUE( World.Files.AddFile( "Mods/Fragile/Main.fake", "fail oops" ) );
        }
        if ( InFrame == 9U )
        {
            World.CheckState( "Fragile", Scripting::EModState::Failed );
            LUMEN_CHECK_HAS_VALUE( World.Files.AddFile( "Mods/Fragile/Main.fake", NoteScript( "fixed" ) ) );
        }
    } );

    LUMEN_CHECK_EQ( World.Failures.size(), 1ULL );
    LUMEN_CHECK_EQ( World.LastNote, FString( "fixed" ) );
    LUMEN_CHECK_EQ( World.Attached.size(), 2ULL );
}

LUMEN_TEST( ModManager, AModThatNeverLoadedIsLoadedOnceItsFileIsFixed )
{
    FModEngine World( 12ULL );
    AddMod( World.Files, "Typo", "fail now" );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 5U )
        {
            World.CheckState( "Typo", Scripting::EModState::Failed );
            LUMEN_CHECK_HAS_VALUE( World.Files.AddFile( "Mods/Typo/Main.fake", NoteScript( "fixed" ) ) );
        }
    } );

    LUMEN_CHECK_EQ( World.Failures.size(), 1ULL );
    LUMEN_CHECK_EQ( World.LastNote, FString( "fixed" ) );
}

LUMEN_TEST( ModManager, UnloadingAModDestroysItsContext )
{
    FModEngine World( 8ULL );
    AddMod( World.Files, "Noisy", NoteScript( "noisy" ) );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 4U )
        {
            const auto Unloaded = World.Unload( "Noisy" );
            LUMEN_CHECK_HAS_VALUE( Unloaded );
            LUMEN_CHECK_EQ( Unloaded->Names[0], FString( "Noisy" ) );
        }
        if ( InFrame == 6U )
        {
            World.CheckState( "Noisy", Scripting::EModState::Unloaded );
        }
    } );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Noisy" ), 1U );
}

LUMEN_TEST( ModManager, AnUpdateThatFailsIsReportedOnceAndSilencedUntilTheNextReload )
{
    FModEngine World( 9ULL );
    World.Language.Log.Hooks       = { "OnLoad", "OnUpdate", "OnUnload" };
    World.Language.Log.FailingHook = "OnUpdate";
    AddMod( World.Files, "Ticker", NoteScript( "tick" ) );

    World.Run( [] ( const UInt32 )
    {
    } );

    LUMEN_CHECK_EQ( World.Language.Log.Count( "hook OnUpdate" ), 1U );
    LUMEN_CHECK_EQ( World.Failures.size(), 1ULL );
    LUMEN_CHECK_TRUE( Contains( World.Failures[0], "Ticker: hook failed" ) );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "hook OnUnload" ), 1U );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Ticker" ), 1U );
}

LUMEN_TEST( ModManager, UnloadingAModUnloadsItsDependentsAndFreesTheName )
{
    FModEngine World( 9ULL );
    AddMod( World.Files, "Base", NoteScript( "base" ) );
    AddMod( World.Files, "Addon", NoteScript( "addon" ), "[\"Base\"]" );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 4U )
        {
            const auto Reply = World.Unload( "base" );
            LUMEN_CHECK_HAS_VALUE( Reply );
            LUMEN_CHECK_EQ( Reply->Names.size(), 2ULL );
        }
        if ( InFrame == 6U )
        {
            World.CheckState( "Base", Scripting::EModState::Unloaded );
            World.CheckState( "Addon", Scripting::EModState::Unloaded );
            const auto Dependent = World.Load( "Addon" );
            LUMEN_CHECK_HAS_ERROR( Dependent );
            LUMEN_CHECK_TRUE( Contains( Dependent.Error().Message, "depends on 'Base'" ) );
            LUMEN_CHECK_HAS_VALUE( World.Load( "Base" ) );
        }
    } );

    LUMEN_CHECK_EQ( World.Detached.size(), 2ULL );
    LUMEN_CHECK_EQ( World.Detached[0], FString( "Mod.Addon" ) );
    LUMEN_CHECK_EQ( World.Detached[1], FString( "Mod.Base" ) );
    LUMEN_CHECK_EQ( World.Attached.size(), 3ULL );
}

LUMEN_TEST( ModManager, TheReplRunsChunksInTheAttachedModWithItsPermissions )
{
    FModEngine World( 9ULL );
    AddMod( World.Files, "Scripty", NoteScript( "hello" ) );
    AddMod( World.Files, "Other", NoteScript( "other" ) );
    World.Provider->ServeOther();

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 4U )
        {
            LUMEN_CHECK_HAS_ERROR( World.Attach( "Missing" ) );
            const auto Attached = World.Attach( "Scripty" );
            LUMEN_CHECK_HAS_VALUE( Attached );
            LUMEN_CHECK_EQ( Attached->Name, FString( "Scripty" ) );
            LUMEN_CHECK_EQ( World.Prompt(), FString( "Scripty:fake>" ) );

            const auto Typed = World.Evaluate( "Tests.Double {\"Value\":4}" );
            LUMEN_CHECK_HAS_VALUE( Typed );
            LUMEN_CHECK_EQ( Typed->Values.size(), 1ULL );
            LUMEN_CHECK_EQ( World.Provider->LastCaller, FString( "Mod.Scripty" ) );

            const auto Denied = World.Evaluate( "Other.Double {\"Value\":1}" );
            LUMEN_CHECK_HAS_ERROR( Denied );
            LUMEN_CHECK_TRUE( Denied.Error().Code == Script::EScriptErrorCode::PermissionDenied );

            LUMEN_CHECK_HAS_VALUE( World.Grant( "Scripty", "Other.*" ) );
            LUMEN_CHECK_HAS_VALUE( World.Evaluate( "Other.Double {\"Value\":1}" ) );
            LUMEN_CHECK_HAS_ERROR( World.Evaluate( "Other.Double {\"Value\":1}", "Other" ) );

            /** NOTE: Leaving needs no capability, unlike the rest of the namespace. */
            LUMEN_CHECK_HAS_ERROR( World.Evaluate( "Mod.List {}" ) );
            LUMEN_CHECK_HAS_VALUE( World.Evaluate( "Mod.Detach {}" ) );
            LUMEN_CHECK_EQ( World.Prompt(), FString( "lua>" ) );
            LUMEN_CHECK_HAS_VALUE( World.Attach( "Scripty" ) );
        }
        if ( InFrame == 6U )
        {
            const auto Detached = World.Detach();
            LUMEN_CHECK_HAS_VALUE( Detached );
            LUMEN_CHECK_TRUE( Detached->Name.empty() );
            LUMEN_CHECK_EQ( World.Prompt(), FString( "lua>" ) );

            const auto Own = World.Evaluate( "return 6 * 7" );
            LUMEN_CHECK_HAS_VALUE( Own );
            LUMEN_CHECK_EQ( Own->Values.front().Magnitude, 42ULL );
        }
    } );
}

LUMEN_TEST( ModManager, AGrantSurvivesAReload )
{
    FModEngine World( 12ULL );
    AddMod( World.Files, "Scripty", NoteScript( "hello" ) );
    World.Provider->ServeOther();

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 4U )
        {
            LUMEN_CHECK_HAS_VALUE( World.Grant( "Scripty", "Other.*" ) );
            LUMEN_CHECK_HAS_VALUE( World.Reload( "Scripty" ) );
        }
        if ( InFrame == 7U )
        {
            LUMEN_CHECK_HAS_VALUE( World.Evaluate( "Other.Double {\"Value\":1}", "Scripty" ) );
            LUMEN_CHECK_EQ( World.Find( "Scripty" )->Permissions.size(), 2ULL );
        }
    } );

    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Scripty" ), 2U );
}

LUMEN_TEST( ModManager, NewCreatesTheModFromTheTemplateAndLoadsIt )
{
    Filesystem::IFileSystem &Disk = Filesystem::GetDefaultFileSystem();
    const auto Executable         = Filesystem::GetExecutableDirectory();
    LUMEN_CHECK_TRUE( Executable.HasValue() );
    const Filesystem::FPath Root = *Executable / "ModNewTest";
    static_cast<void>( Disk.DeleteDirectory( Root, true ) );
    LUMEN_CHECK_HAS_VALUE( Disk.CreateDirectories( Root / "Template" / "Lib" ) );
    const FString Base = Root.ToString() + "/";

    LUMEN_CHECK_HAS_VALUE( Filesystem::FFile::WriteAllText(
        Disk, Root / "Template" / "mod.toml", "Name = \"@ModName@\"\nLanguage = \"Fake\"\nCapabilities = [\"Tests.*\"]\n" ) );
    LUMEN_CHECK_HAS_VALUE(
        Filesystem::FFile::WriteAllText( Disk, Root / "Template" / "Main.fake", NoteScript( "made by @ModName@" ) ) );
    LUMEN_CHECK_HAS_VALUE( Filesystem::FFile::WriteAllText( Disk, Root / "Template" / "Lib" / "Util.fake", "Tests.Note {}" ) );

    {
        FModEngine World( 8ULL, false, &Disk, Base );
        World.Run( [&World, &Disk, &Root] ( const UInt32 InFrame )
        {
            if ( InFrame == 1U )
            {
                LUMEN_CHECK_EQ( World.List().Mods.size(), 0ULL );
                LUMEN_CHECK_HAS_ERROR( World.New( "../evil" ) );
                LUMEN_CHECK_HAS_ERROR( World.New( "Fresh", "Other" ) );
                LUMEN_CHECK_FALSE( Disk.DirectoryExists( Root / "Mods" / "Fresh" ) );

                const auto Created = World.New( "Fresh" );
                LUMEN_CHECK_HAS_VALUE( Created );
                LUMEN_CHECK_EQ( Created->Names[0], FString( "Fresh" ) );
                LUMEN_CHECK_HAS_ERROR( World.New( "fresh" ) );
            }
            if ( InFrame == 4U )
            {
                World.CheckState( "Fresh", Scripting::EModState::Loaded );
                const auto Directory = World.Directory( "Fresh" );
                LUMEN_CHECK_HAS_VALUE( Directory );
                LUMEN_CHECK_TRUE( Contains( Directory->Path, "Fresh" ) );
            }
        } );

        LUMEN_CHECK_TRUE( Disk.FileExists( Root / "Mods" / "Fresh" / "Lib" / "Util.fake" ) );
        LUMEN_CHECK_EQ( World.LastNote, FString( "made by Fresh" ) );
        LUMEN_CHECK_EQ( World.Attached.size(), 1ULL );
    }

    static_cast<void>( Disk.DeleteDirectory( Root, true ) );
}

LUMEN_TEST( ModManager, WithoutConfiguredRootsAGameOnlySeesItsOwnMods )
{
    const auto Shared = Filesystem::GetExecutableDirectory();
    const auto Own    = Filesystem::GetExecutableResourceDirectory();
    LUMEN_CHECK_TRUE( Shared.HasValue() and Own.HasValue() );

    /** NOTE: Every game of a build tree has the same executable directory. */
    Filesystem::FMemoryFileSystem Files;
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( ( *Own / "Mods/Mine/mod.toml" ).ToString(), ModToml( "Mine" ) ) );
    LUMEN_CHECK_HAS_VALUE(
        Files.AddFile( ( *Shared / "OtherGame.resources/Mods/Theirs/mod.toml" ).ToString(), ModToml( "Theirs" ) ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( ( *Shared / "Mods/Nobodys/mod.toml" ).ToString(), ModToml( "Nobodys" ) ) );

    const Runtime::FEngineConfig Config;
    Runtime::FEngineBus Bus;
    Scripting::FScriptingModule Module( Bus, Config, Files );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    const auto Listed = Bus.Request( Topics::Mod::List, Scripting::FModEmptyQuery{} );
    Module.OnStop();

    LUMEN_CHECK_HAS_VALUE( Listed );
    LUMEN_CHECK_TRUE( Listed->Issues.empty() );
    LUMEN_CHECK_EQ( Listed->Mods.size(), 1ULL );
    LUMEN_CHECK_EQ( Listed->Mods[0].Name, FString( "Mine" ) );
}

LUMEN_TEST( ModManager, ModsLoadByHandWhenTheStartLoadIsOff )
{
    FModEngine World( 6ULL, false );
    AddMod( World.Files, "Manual", NoteScript( "manual" ) );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 2U )
        {
            World.CheckState( "Manual", Scripting::EModState::Unloaded );
            LUMEN_CHECK_HAS_ERROR( World.Load( "Nope" ) );
            LUMEN_CHECK_HAS_ERROR( World.Load( "" ) );
            LUMEN_CHECK_HAS_VALUE( World.Load( "Manual" ) );
            LUMEN_CHECK_HAS_VALUE( World.Load( "Manual" ) );
        }
    } );

    LUMEN_CHECK_EQ( World.LastNote, FString( "manual" ) );
}

LUMEN_TEST( ModManager, AModWhoseLanguageIsNotRegisteredFailsWithTheLanguageName )
{
    FModEngine World( 5ULL );
    LUMEN_CHECK_HAS_VALUE( World.Files.AddFile( "Mods/Lost/mod.toml", "Name = \"Lost\"\nLanguage = \"Klingon\"\n" ) );
    LUMEN_CHECK_HAS_VALUE( World.Files.AddFile( "Mods/Lost/Main.klingon", "x" ) );

    World.Run( [] ( const UInt32 )
    {
    } );

    LUMEN_CHECK_EQ( World.Failures.size(), 1ULL );
    LUMEN_CHECK_TRUE( Contains( World.Failures[0], "'Klingon' is registered" ) );
}

LUMEN_TEST( ModManager, ReloadingAQueuedModKeepsTheNewInstanceTracked )
{
    FModEngine World( 7ULL, false );
    AddMod( World.Files, "Beta", NoteScript( "beta" ) );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 1U )
        {
            LUMEN_CHECK_HAS_VALUE( World.Load( "Beta" ) );
            LUMEN_CHECK_HAS_VALUE( World.Reload( "Beta" ) );
        }
        if ( InFrame == 4U )
        {
            World.CheckState( "Beta", Scripting::EModState::Loaded );
            LUMEN_CHECK_HAS_VALUE( World.Unload( "Beta" ) );
        }
        if ( InFrame == 6U )
        {
            World.CheckState( "Beta", Scripting::EModState::Unloaded );
        }
    } );

    LUMEN_CHECK_EQ( World.Language.Log.Count( "exec " + NoteScript( "beta" ) ), 1U );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Beta" ), 1U );
    LUMEN_CHECK_TRUE( World.Failures.empty() );
}

LUMEN_TEST( ModManager, UnloadingAModCancelsItsPendingHotReload )
{
    FModEngine World( 9ULL );
    AddMod( World.Files, "Base", NoteScript( "base" ) );
    AddMod( World.Files, "Addon", NoteScript( "addon" ), "[\"Base\"]" );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 3U )
        {
            LUMEN_CHECK_HAS_VALUE( World.Files.AddFile( "Mods/Base/Main.fake", NoteScript( "changed" ) ) );
        }
        if ( InFrame == 4U )
        {
            const auto Unloaded = World.Unload( "Base" );
            LUMEN_CHECK_HAS_VALUE( Unloaded );
            LUMEN_CHECK_EQ( Unloaded->Names.size(), 2ULL );
        }
    } );

    LUMEN_CHECK_EQ( World.Attached.size(), 2ULL );
    LUMEN_CHECK_EQ( World.Detached.size(), 2ULL );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "exec " + NoteScript( "changed" ) ), 0U );
    LUMEN_CHECK_TRUE( World.Failures.empty() );
}

LUMEN_TEST( ModManager, LoadingANewModFromOnUpdateDoesNotInvalidateTheUpdateLoop )
{
    Filesystem::IFileSystem &Disk = Filesystem::GetDefaultFileSystem();
    const auto Executable         = Filesystem::GetExecutableDirectory();
    LUMEN_CHECK_TRUE( Executable.HasValue() );
    const Filesystem::FPath Root = *Executable / "ModReentrantUpdateTest";
    static_cast<void>( Disk.DeleteDirectory( Root, true ) );
    LUMEN_CHECK_HAS_VALUE( Disk.CreateDirectories( Root / "Template" ) );
    LUMEN_CHECK_HAS_VALUE( Filesystem::FFile::WriteAllText(
        Disk, Root / "Template" / "mod.toml", "Name = \"@ModName@\"\nLanguage = \"Fake\"\nCapabilities = [\"Tests.*\"]\n" ) );
    LUMEN_CHECK_HAS_VALUE(
        Filesystem::FFile::WriteAllText( Disk, Root / "Template" / "Main.fake", NoteScript( "made by @ModName@" ) ) );
    LUMEN_CHECK_HAS_VALUE( Disk.CreateDirectories( Root / "Mods" / "Ticker" ) );
    LUMEN_CHECK_HAS_VALUE( Filesystem::FFile::WriteAllText( Disk, Root / "Mods" / "Ticker" / "mod.toml", ModToml( "Ticker" ) ) );
    LUMEN_CHECK_HAS_VALUE(
        Filesystem::FFile::WriteAllText( Disk, Root / "Mods" / "Ticker" / "Main.fake", NoteScript( "tick" ) ) );
    const FString Base = Root.ToString() + "/";

    {
        FModEngine World( 8ULL, false, &Disk, Base );
        World.Language.Log.Hooks = { "OnLoad", "OnUpdate" };

        Bool bLoaded              = false;
        World.Language.Log.OnHook = [&World, &bLoaded] ( const FStringView InHook )
        {
            if ( InHook == "OnUpdate" and not bLoaded )
            {
                bLoaded = true;
                LUMEN_CHECK_HAS_VALUE( World.New( "Fresh" ) );
            }
        };

        World.Run( [&World, &bLoaded] ( const UInt32 InFrame )
        {
            if ( InFrame == 1U )
            {
                LUMEN_CHECK_HAS_VALUE( World.Load( "Ticker" ) );
            }
            if ( InFrame == 6U )
            {
                LUMEN_CHECK_TRUE( bLoaded );
                World.CheckState( "Ticker", Scripting::EModState::Loaded );
                World.CheckState( "Fresh", Scripting::EModState::Loaded );
            }
        } );

        LUMEN_CHECK_TRUE( World.Language.Log.Count( "hook OnUpdate" ) >= 2U );
        LUMEN_CHECK_TRUE( World.Failures.empty() );
    }

    static_cast<void>( Disk.DeleteDirectory( Root, true ) );
}

} // namespace Lumen
