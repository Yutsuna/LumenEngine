/**
 * @file ModManagerTests.cpp
 * @brief The mod system on a real, headless engine: mods on an in-memory disk, run by a language with no VM.
 */

#include <Filesystem/File.hpp>
#include <Filesystem/MemoryFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <ScriptingModule.hpp>

#include <Engine/EngineRuntime.hpp>

#include <Scripting/ModService.hpp>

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

    /** @brief The chunk a mod runs when it loads: one command to the provider, which proves who ran. */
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

    [[nodiscard]] Scripting::FModExecuteRequest Execute ( const FStringView InSource, const FStringView InMod = {} )
    {
        Scripting::FModExecuteRequest Request;
        Request.Mod    = FString( InMod );
        Request.Source = FString( InSource );
        return Request;
    }

    /** @brief The engine of the tests: provider, console, scripting and a language, started in the engine's order. */
    struct FModEngine
    {
        /** @param InDisk The disk the mods live on: the in-memory one, or the real one under InBase when files must be written.
         */
        explicit FModEngine ( const UInt64 InMaxFrames,
                              const Bool bInLoadMods                = true,
                              Filesystem::IFileSystem *const InDisk = nullptr,
                              const FStringView InBase              = {} )
            : Engine( MakeModConfig( InMaxFrames, bInLoadMods, InBase ) )
        {
            Runtime::FEngineBus &Bus = Engine.GetBus();
            Console                  = new Tests::FConsoleStub( Bus );
            LUMEN_CHECK_HAS_VALUE( Engine.AddModule( TUniquePtr<Runtime::FEngineModule>( Console ) ) );
            LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<Scripting::FScriptingModule>(
                Bus, MakeModConfig( InMaxFrames, bInLoadMods, InBase ),
                InDisk != nullptr ? *InDisk : static_cast<Filesystem::IFileSystem &>( Files ) ) ) );
            Provider = new Tests::FProviderModule( Bus );
            LUMEN_CHECK_HAS_VALUE( Engine.AddModule( TUniquePtr<Runtime::FEngineModule>( Provider ) ) );
            Host = new Tests::FLanguageHost( Bus, "ScriptingFake", Language );
            LUMEN_CHECK_HAS_VALUE( Engine.AddModule( TUniquePtr<Runtime::FEngineModule>( Host ) ) );
        }

        /** @brief Runs frames; Step( Frame ) runs in Frame.Update of each one, after the mod manager. */
        void Run ( TFunction<void( UInt32 InFrame )> InStep )
        {
            Step = std::move( InStep );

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

        [[nodiscard]] FString ConsoleText ( const FStringView InCommand, const TVector<FString> &InArguments = {} )
        {
            auto Reply = Console->Run( InCommand, InArguments );
            return Reply ? *Reply : FString( "ERROR: " ) + Reply.Error().Message;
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
        /** @brief The provider dies with the engine: what the tests read afterwards is copied while it lives. */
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

        Tests::FPluginScope Plugins{ false };
        Filesystem::FMemoryFileSystem Files;
        Runtime::FEngineRuntime Engine;
        Tests::FFakeLanguage Language{ "Fake", ".fake" };
        Tests::FConsoleStub *Console     = nullptr;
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
            const FString List = World.ConsoleText( "mod.list" );
            LUMEN_CHECK_TRUE( Contains( List, "Base  0.1.0  Fake  Loaded" ) );
            LUMEN_CHECK_TRUE( Contains( List, "Addon  0.1.0  Fake  Loaded" ) );
            LUMEN_CHECK_TRUE( Contains( List, "may use: Tests.*" ) );
        }
    } );

    /** NOTE: Directory order would start Addon first; the dependency decides. */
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
            const FString List = World.ConsoleText( "mod.list" );
            LUMEN_CHECK_TRUE( Contains( List, "Good  0.1.0  Fake  Loaded" ) );
            LUMEN_CHECK_TRUE( Contains( List, "Broken  0.1.0  Fake  Failed" ) );
            LUMEN_CHECK_TRUE( Contains( List, "script failed" ) );
            LUMEN_CHECK_TRUE( Contains( List, "Child  0.1.0  Fake  Failed" ) );
            LUMEN_CHECK_TRUE( Contains( List, "Ghosted  0.1.0  Fake  Failed" ) );
            LUMEN_CHECK_TRUE( Contains( List, "'Nobody', which is not installed" ) );
        }
    } );

    LUMEN_CHECK_EQ( World.LastNote, FString( "good" ) );

    /**
     * INFO: Broken fails in the engine, Child as its dependent (queued behind it, so detached) and Ghosted at once.
     */
    LUMEN_CHECK_EQ( World.Failures.size(), 3ULL );
    LUMEN_CHECK_TRUE( Contains( World.Failures[0], "Ghosted" ) );
    LUMEN_CHECK_TRUE( Contains( World.Failures[1], "Broken: " ) );
    LUMEN_CHECK_TRUE( Contains( World.Failures[2], "Child: depends on 'Broken', which failed to load" ) );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Broken" ), 1U );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Child" ), 0U );

    /**
     * INFO: Child's attach was already queued behind Broken's: cancelling it must stop it before any script runs.
     */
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

    /** NOTE: Down to the last frame the three are running again, and nobody failed. */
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
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.list" ), "Fragile  0.1.0  Fake  Failed" ) );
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
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.list" ), "Typo  0.1.0  Fake  Failed" ) );
            LUMEN_CHECK_HAS_VALUE( World.Files.AddFile( "Mods/Typo/Main.fake", NoteScript( "fixed" ) ) );
        }
    } );

    LUMEN_CHECK_EQ( World.Failures.size(), 1ULL );
    LUMEN_CHECK_EQ( World.LastNote, FString( "fixed" ) );
}

LUMEN_TEST( ModManager, AStoppedModGivesBackWhatItRegisteredByName )
{
    FModEngine World( 8ULL );
    AddMod( World.Files, "Noisy", NoteScript( "noisy" ) );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 4U )
        {
            LUMEN_CHECK_EQ( World.Console->Releases, 0U );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.unload", { "Noisy" } ), "Unloaded Noisy" ) );
        }
        if ( InFrame == 6U )
        {
            LUMEN_CHECK_EQ( World.Console->Releases, 1U );
            LUMEN_CHECK_TRUE( World.Console->Has( "mod.list" ) );
        }
    } );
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

    /** NOTE: Started at frame 2, updated from frame 3: one failing call, then nothing more. */
    LUMEN_CHECK_EQ( World.Language.Log.Count( "hook OnUpdate" ), 1U );
    LUMEN_CHECK_EQ( World.Failures.size(), 1ULL );
    LUMEN_CHECK_TRUE( Contains( World.Failures[0], "Ticker: hook failed" ) );

    /**
     * INFO: Stopping the engine unloads the mod like any other detach.
     */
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
            const FString Reply = World.ConsoleText( "mod.unload", { "base" } );
            LUMEN_CHECK_TRUE( Contains( Reply, "Unloaded Base and its dependents: Addon" ) );
        }
        if ( InFrame == 6U )
        {
            const FString List = World.ConsoleText( "mod.list" );
            LUMEN_CHECK_TRUE( Contains( List, "Base  0.1.0  Fake  Unloaded" ) );
            LUMEN_CHECK_TRUE( Contains( List, "Addon  0.1.0  Fake  Unloaded" ) );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.load", { "Addon" } ), "depends on 'Base'" ) );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.load", { "Base" } ), "Loading Base" ) );
        }
    } );

    LUMEN_CHECK_EQ( World.Detached.size(), 2ULL );
    LUMEN_CHECK_EQ( World.Detached[0], FString( "Mod.Addon" ) );
    LUMEN_CHECK_EQ( World.Detached[1], FString( "Mod.Base" ) );

    /** NOTE: Without hot reload noise: the base came back by hand, so it is the only one running again. */
    LUMEN_CHECK_EQ( World.Attached.size(), 3ULL );
}

LUMEN_TEST( ModManager, TheConsoleRunsChunksInTheAttachedModWithItsPermissions )
{
    FModEngine World( 9ULL );
    AddMod( World.Files, "Scripty", NoteScript( "hello" ) );
    AddMod( World.Files, "Other", NoteScript( "other" ) );
    World.Provider->ServeOther();

    World.Run( [&World] ( const UInt32 InFrame )
    {
        Runtime::FEngineBus &Bus = World.Engine.GetBus();
        if ( InFrame == 4U )
        {
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.attach", { "Missing" } ), "no mod named" ) );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.attach", { "Scripty" } ), "runs in the mod Scripty" ) );

            /** NOTE: `lua` follows the attachment: the prompt names the mod, and the text runs in its context. */
            LUMEN_CHECK_EQ( World.Console->PromptOf( "lua" ), FString( "Scripty:fake>" ) );
            const auto Typed = World.Console->RunValue( "lua", { "Tests.Double {\"Value\":4}" } );
            LUMEN_CHECK_HAS_VALUE( Typed );
            LUMEN_CHECK_TRUE( Typed->Kind == Parser::EValueKind::Object );

            const auto Echo = Bus.Request( Topics::Scripting::ExecuteInMod, Execute( "Tests.Double {\"Value\":4}" ) );
            LUMEN_CHECK_HAS_VALUE( Echo );
            LUMEN_CHECK_HAS_VALUE( *Echo );
            LUMEN_CHECK_EQ( ( *Echo )->Values.size(), 1ULL );
            LUMEN_CHECK_EQ( World.Provider->LastCaller, FString( "Mod.Scripty" ) );

            /** NOTE: Its capabilities are Tests.*: the other namespace is out of reach until it is granted. */
            const auto Denied = Bus.Request( Topics::Scripting::ExecuteInMod, Execute( "Other.Double {\"Value\":1}" ) );
            LUMEN_CHECK_HAS_VALUE( Denied );
            LUMEN_CHECK_HAS_ERROR( *Denied );
            LUMEN_CHECK_TRUE( ( *Denied ).Error().Code == Script::EScriptErrorCode::PermissionDenied );

            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.grant", { "Scripty", "Other.*" } ), "Other.*" ) );
            const auto Allowed = Bus.Request( Topics::Scripting::ExecuteInMod, Execute( "Other.Double {\"Value\":1}" ) );
            LUMEN_CHECK_HAS_VALUE( Allowed );
            LUMEN_CHECK_HAS_VALUE( *Allowed );

            /** NOTE: Another mod can be addressed by name without attaching to it. */
            const auto Named = Bus.Request( Topics::Scripting::ExecuteInMod, Execute( "Other.Double {\"Value\":1}", "Other" ) );
            LUMEN_CHECK_HAS_VALUE( Named );
            LUMEN_CHECK_HAS_ERROR( *Named );
        }
        if ( InFrame == 6U )
        {
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.detach" ), "Detached from the mod Scripty" ) );
            LUMEN_CHECK_EQ( World.Console->PromptOf( "lua" ), FString( "lua>" ) );

            /** NOTE: Attached to nothing, a chunk runs in the console's own context, not in a mod. */
            const auto Own = Bus.Request( Topics::Scripting::ExecuteInMod, Execute( "return 6 * 7" ) );
            LUMEN_CHECK_HAS_VALUE( Own );
            LUMEN_CHECK_HAS_VALUE( *Own );
            LUMEN_CHECK_EQ( ( *Own )->Values.size(), 1ULL );
            LUMEN_CHECK_EQ( ( *Own )->Values.front().Magnitude, 42ULL );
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
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.grant", { "Scripty", "Other.*" } ), "Other.*" ) );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.reload", { "Scripty" } ), "Reloading Scripty" ) );
        }
        if ( InFrame == 7U )
        {
            const auto Allowed = World.Engine.GetBus().Request( Topics::Scripting::ExecuteInMod,
                                                                Execute( "Other.Double {\"Value\":1}", "Scripty" ) );
            LUMEN_CHECK_HAS_VALUE( Allowed );
            LUMEN_CHECK_HAS_VALUE( *Allowed );
        }
    } );

    LUMEN_CHECK_EQ( World.Language.Log.Count( "destroyed Scripty" ), 2U );
}

LUMEN_TEST( ModManager, NewCreatesTheModFromTheTemplateAndLoadsIt )
{
    /**
     * INFO: The in-memory disk cannot create files through a handle, so this one test runs on the real disk, beside the test
     *       binary.
     */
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
                LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.list" ), "no mod is installed" ) );
                LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.new", { "../evil" } ), "not a mod name" ) );
                LUMEN_CHECK_TRUE(
                    Contains( World.ConsoleText( "mod.new", { "Fresh", "Other" } ), "written for Fake, not Other" ) );
                LUMEN_CHECK_FALSE( Disk.DirectoryExists( Root / "Mods" / "Fresh" ) );

                const FString Created = World.ConsoleText( "mod.new", { "Fresh" } );
                LUMEN_CHECK_MSG( Contains( Created, "Created Fresh in " ), Created );
                LUMEN_CHECK_TRUE( Contains( Created, "Loading Fresh" ) );
                LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.new", { "fresh" } ), "already installed" ) );
            }
            if ( InFrame == 4U )
            {
                LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.list" ), "Fresh  0.1.0  Fake  Loaded" ) );
                LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.open", { "Fresh" } ), "Fresh" ) );
            }
        } );

        LUMEN_CHECK_TRUE( Disk.FileExists( Root / "Mods" / "Fresh" / "Lib" / "Util.fake" ) );
        LUMEN_CHECK_EQ( World.LastNote, FString( "made by Fresh" ) );
        LUMEN_CHECK_EQ( World.Attached.size(), 1ULL );
    }

    static_cast<void>( Disk.DeleteDirectory( Root, true ) );
}

LUMEN_TEST( ModManager, ModsLoadByHandWhenTheStartLoadIsOff )
{
    FModEngine World( 6ULL, false );
    AddMod( World.Files, "Manual", NoteScript( "manual" ) );

    World.Run( [&World] ( const UInt32 InFrame )
    {
        if ( InFrame == 2U )
        {
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.list" ), "Manual  0.1.0  Fake  Unloaded" ) );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.load", { "Nope" } ), "no mod named 'Nope'" ) );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.load" ), "a mod name is needed" ) );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.load", { "Manual" } ), "Loading Manual" ) );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.load", { "Manual" } ), "already loaded" ) );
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
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.load", { "Beta" } ), "Loading Beta" ) );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.reload", { "Beta" } ), "Reloading Beta" ) );
        }
        if ( InFrame == 4U )
        {
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.list" ), "Beta  0.1.0  Fake  Loaded" ) );
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.unload", { "Beta" } ), "Unloaded Beta" ) );
        }
        if ( InFrame == 6U )
        {
            LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.list" ), "Beta  0.1.0  Fake  Unloaded" ) );
        }
    } );

    /**
     * INFO: The cancelled first attach never runs; the second attach is the one that stays loaded and unloads cleanly.
     */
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
            /**
             * INFO: Frame 4's poll moved the change into the debounce queue; unloading now must drop it from there.
             */
            LUMEN_CHECK_TRUE(
                Contains( World.ConsoleText( "mod.unload", { "Base" } ), "Unloaded Base and its dependents: Addon" ) );
        }
    } );

    LUMEN_CHECK_EQ( World.Attached.size(), 2ULL );
    LUMEN_CHECK_EQ( World.Detached.size(), 2ULL );
    LUMEN_CHECK_EQ( World.Language.Log.Count( "exec " + NoteScript( "changed" ) ), 0U );
    LUMEN_CHECK_TRUE( World.Failures.empty() );
}

LUMEN_TEST( ModManager, LoadingANewModFromOnUpdateDoesNotInvalidateTheUpdateLoop )
{
    /**
     * INFO: mod.new writes through a file handle, which the in-memory disk does not support, so this runs on the real disk.
     */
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
                LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.new", { "Fresh" } ), "Loading Fresh" ) );
            }
        };

        World.Run( [&World, &bLoaded] ( const UInt32 InFrame )
        {
            if ( InFrame == 1U )
            {
                LUMEN_CHECK_TRUE( Contains( World.ConsoleText( "mod.load", { "Ticker" } ), "Loading Ticker" ) );
            }
            if ( InFrame == 6U )
            {
                LUMEN_CHECK_TRUE( bLoaded );
                const FString List = World.ConsoleText( "mod.list" );
                LUMEN_CHECK_TRUE( Contains( List, "Ticker  0.1.0  Fake  Loaded" ) );
                LUMEN_CHECK_TRUE( Contains( List, "Fresh  0.1.0  Fake  Loaded" ) );
            }
        } );

        LUMEN_CHECK_TRUE( World.Language.Log.Count( "hook OnUpdate" ) >= 2U );
        LUMEN_CHECK_TRUE( World.Failures.empty() );
    }

    static_cast<void>( Disk.DeleteDirectory( Root, true ) );
}

} // namespace Lumen
