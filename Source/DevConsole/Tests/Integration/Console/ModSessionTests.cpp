/**
 * @file ModSessionTests.cpp
 * @brief A whole headless engine driven from Lua: a mod in the game's world with the real console and the real input, and
 *        the render settings typed in the console.
 */

#include <Core/NonCopyable.hpp>

#include <Filesystem/Directory.hpp>
#include <Filesystem/File.hpp>

#include <Actors/ActorTypeRegistrar.hpp>

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>

#include <Scripting/ModService.hpp>

#include <Services/ConsoleService.hpp>
#include <Services/InputService.hpp>
#include <Services/WorldService.hpp>

#include <Tests/UnitTest.hpp>

#include <World/SpatialActor.hpp>

#include <exception>

namespace Lumen
{

namespace
{

    constexpr FStringView ModToml = R"(
Name = "Spheres"
Capabilities = ["World.Find", "Input.RegisterButton", "Spheres.*", "Debug.SetStat"]
)";

    constexpr FStringView ModScript = R"(
local World
local Total = 0

function Spheres (Count)
    for _ = 1, Count or 1 do
        World:Spawn("Sphere")
    end
    Total = Total + (Count or 1)
    Lumen.Debug.SetStat { Name = "Total", Value = Total }
    return Total
end

function OnLoad ()
    World = Lumen.World.Find { Name = "Main" }
    Spheres(2)
    Lumen.Input.RegisterButton { Name = "Spheres.Add", Keys = { "C" } }
    Lumen.Spheres.Add:Subscribe(function () Spheres(1) end)
end
)";

    Int32 AliveSpheres = 0;

    /** @brief What the mod spawns: counted, so that a leaked one is seen. */
    class ASphereActor final : public TSpatialActor<ASphereActor>
    {
    public:

        using Messages = TMessageList<>;

        explicit ASphereActor ( const FActorContext &InContext ) noexcept : TSpatialActor( InContext )
        {
            ++AliveSpheres;
        }

        ~ASphereActor () noexcept override
        {
            --AliveSpheres;
        }
    };

    /** @brief A mod installed where a game finds its own, `<executable>.resources/Mods`, until the scope ends. */
    class FInstalledMod final : public FNonCopyable
    {
    public:

        FInstalledMod ( const FStringView InName, const FStringView InDescriptor, const FStringView InScript ) noexcept
            : Directory( Filesystem::GetExecutableResourceDirectory().ValueOr( Filesystem::FPath() ) / "Mods" / InName ),
              bIsInstalled( Filesystem::FDirectory::CreateDirectories( Directory ).HasValue() and
                            Filesystem::FFile::WriteAllText( Directory / "mod.toml", InDescriptor ).HasValue() and
                            Filesystem::FFile::WriteAllText( Directory / "Main.lua", InScript ).HasValue() )
        {
            /* */
        }

        ~FInstalledMod () noexcept
        {
            Filesystem::FDirectory::Delete( Directory, true );
        }

        [[nodiscard]] Bool IsInstalled () const noexcept
        {
            return bIsInstalled;
        }

    private:

        Filesystem::FPath Directory;
        Bool bIsInstalled = false;
    };

    /** @brief What a run leaves to the test, which outlives the engine. */
    struct FSessionReport final
    {
        TVector<FString> Failures;
        std::exception_ptr Assertion;
        UInt32 Frame = 0U;
    };

    /** @brief The game of the tests: one shared world, and what a player does each frame. */
    class FGameModule final : public Runtime::FEngineModule
    {
    public:

        FGameModule ( Runtime::FEngineBus &InBus,
                      FSessionReport &InReport,
                      TFunction<void( FGameModule &, UInt32 )> InStep ) noexcept
            : FEngineModule( InBus, "Game" ), Report( InReport ), Step( std::move( InStep ) )
        {
            /* */
        }

        /** @brief What the console answers to a line, or its error. */
        [[nodiscard]] FString Type ( const FStringView InLine )
        {
            const auto Reply = Request( Topics::Console::Execute, FString( InLine ) );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return *Reply ? **Reply : FString( "ERROR: " ) + Reply->Error().Message;
        }

        /** @brief Types a line that must succeed; a refusal fails the test with its message. */
        void Run ( const FStringView InLine )
        {
            const FString Answer = Type( InLine );
            LUMEN_CHECK_MSG( not Answer.starts_with( "ERROR: " ), Answer );
        }

        void Press ( const EKeys::Type InKey ) noexcept
        {
            Publish( Topics::Input::KeyDown, FInputKeyDown{ .Key = InKey, .bIsRepeated = false } );
            Publish( Topics::Input::KeyUp, FInputKeyUp{ .Key = InKey, .bIsRepeated = false } );
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            LUMEN_TRY( Runtime::FActorTypeRegistrar{ GetProviderScope() }.Register<ASphereActor>( "Sphere" ) );
            LUMEN_EXPECT_INTO( World, CallService( Topics::World::Create, FWorldDesc{} ) );
            LUMEN_TRY( RegisterWithProvider( Topics::World::Share, FWorldShare{ .Name = "Main", .World = World },
                                             Topics::World::UnregisterOwner, Runtime::EBusTopicNeed::Required ) );
            Subscribe( Topics::Frame::Update, this, &FGameModule::OnUpdate );
            Subscribe( Topics::Scripting::ModFailed, this, &FGameModule::OnModFailed );
            return {};
        }

    private:

        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            try
            {
                Step( *this, ++Report.Frame );
            }
            catch ( ... )
            {
                Report.Assertion = std::current_exception();
                Send( Topics::Engine::ExitRequested, Runtime::FBusExitRequested{} );
            }
        }

        void OnModFailed ( const Scripting::FModFailure &InFailure ) noexcept
        {
            Report.Failures.push_back( InFailure.Error.Message );
        }

        FSessionReport &Report;
        FWorldOwner World;
        TFunction<void( FGameModule &, UInt32 )> Step;
    };

    /** @brief An engine without a window that ends by itself after InFrameCount frames, as fast as it can. */
    [[nodiscard]] Runtime::FEngineConfig MakeHeadlessConfig ( const UInt64 InFrameCount ) noexcept
    {
        Runtime::FEngineConfig Config;
        Config.RuntimeConfig.bHeadless      = true;
        Config.RuntimeConfig.MaxFrames      = InFrameCount;
        Config.RenderingConfig.MaxFrameRate = 0U;
        return Config;
    }

    /** @brief Plays InStep each frame in the engine a game gets, linked plugins included; a check it failed fails the test. */
    [[nodiscard]] FSessionReport PlaySession ( const Runtime::FEngineConfig &InConfig,
                                               TFunction<void( FGameModule &, UInt32 )> InStep )
    {
        FSessionReport Report;
        {
            Runtime::FEngineRuntime Engine{ InConfig };
            LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<FGameModule>( Engine.GetBus(), Report, std::move( InStep ) ) ) );
            const auto Ran = Engine.Run();
            LUMEN_CHECK_MSG( Ran.HasValue(), Ran ? "" : Ran.Error().Message.c_str() );
        }
        if ( Report.Assertion )
        {
            std::rethrow_exception( Report.Assertion );
        }
        return Report;
    }

} // namespace

LUMEN_INTEGRATION_TEST( ModSession, AModPlaysInTheGameAndLeavesNothingBehind )
{
    const FInstalledMod Mod{ "Spheres", ModToml, ModScript };
    LUMEN_CHECK_TRUE( Mod.IsInstalled() );

    const auto Play = [] ( FGameModule &InGame, const UInt32 InFrame )
    {
        switch ( InFrame )
        {
        case 3U:
            LUMEN_CHECK_EQ( AliveSpheres, 2 );
            InGame.Run( "Lumen.Mod.Attach { Name = 'Spheres' }" );
            LUMEN_CHECK_EQ( InGame.Type( "Spheres(3)" ), FString( "5" ) );
            InGame.Press( EKeys::C );
            LUMEN_CHECK_EQ( AliveSpheres, 6 );
            LUMEN_CHECK_TRUE( InGame.Type( "Spheres('many')" ).starts_with( "ERROR: " ) );
            LUMEN_CHECK_EQ( InGame.Type( "Spheres()" ), FString( "7" ) );
            InGame.Run( "Lumen.Mod.Detach {}" );
            LUMEN_CHECK_EQ( InGame.Type( "Lumen.Debug.GetStat( 'Custom.Mod.Spheres.Total' )" ), FString( "7" ) );
            InGame.Run( "Lumen.Mod.Unload { Name = 'Spheres' }" );
            break;
        case 6U:
            LUMEN_CHECK_EQ( AliveSpheres, 0 );
            LUMEN_CHECK_TRUE( InGame.Type( "Spheres()" ).starts_with( "ERROR: " ) );
            LUMEN_CHECK_TRUE( InGame.Type( "Lumen.Debug.GetStat( 'Custom.Mod.Spheres.Total' )" ).starts_with( "ERROR: " ) );
            InGame.Press( EKeys::C );
            LUMEN_CHECK_EQ( AliveSpheres, 0 );
            InGame.Run( "Lumen.Mod.Load { Name = 'Spheres' }" );
            break;
        case 9U:
            LUMEN_CHECK_EQ( AliveSpheres, 2 );
            InGame.Run( "Lumen.Mod.Attach { Name = 'Spheres' }" );
            LUMEN_CHECK_EQ( InGame.Type( "Spheres()" ), FString( "3" ) );
            break;
        default:
            break;
        }
    };

    const FSessionReport Report = PlaySession( MakeHeadlessConfig( 12ULL ), Play );
    LUMEN_CHECK_TRUE( Report.Failures.empty() );
    LUMEN_CHECK_TRUE( Report.Frame >= 9U );
    LUMEN_CHECK_EQ( AliveSpheres, 0 );
}

LUMEN_INTEGRATION_TEST( ConsoleSession, RenderSettingsAreReadAndChangedByName )
{
    const auto Play = [] ( FGameModule &InGame, const UInt32 InFrame )
    {
        if ( InFrame != 2U )
        {
            return;
        }

        /**
         * INFO: The configuration is what a session starts with; the console sees it before any is open.
         */
        LUMEN_CHECK_EQ( InGame.Type( "Lumen.Renderer.GetSettings().PathTracing.MaxBounces" ), FString( "5" ) );
        LUMEN_CHECK_TRUE(
            InGame.Type( "Lumen.Renderer.SetSettings { Image = { Exposure = 2 } }" ).contains( "No render session" ) );

        InGame.Run( "World = Lumen.World.Find { Name = 'Main' }" );
        InGame.Run( "Session = Lumen.Renderer.OpenSession { World = World }" );
        LUMEN_CHECK_EQ( InGame.Type( "Lumen.Renderer.SetSettings { AntiAliasing = { Method = 'TAA' }, "
                                     "PathTracing = { Denoise = { PassCount = 2 } } }.AntiAliasing.Method" ),
                        FString( "TAA" ) );
        LUMEN_CHECK_EQ( InGame.Type( "Lumen.Renderer.GetSettings().PathTracing.Denoise.PassCount" ), FString( "2" ) );
        LUMEN_CHECK_EQ( InGame.Type( "Lumen.Renderer.GetSettings().PathTracing.MaxBounces" ), FString( "5" ) );

        const FString Unknown = InGame.Type( "Lumen.Renderer.SetSettings { PathTracing = { MaxBounce = 4 } }" );
        LUMEN_CHECK_MSG( Unknown.starts_with( "ERROR: " ) and Unknown.contains( "MaxBounce" ), Unknown );
        const FString OutOfRange = InGame.Type( "Lumen.Renderer.SetSettings { PathTracing = { MaxBounces = 40 } }" );
        LUMEN_CHECK_MSG( OutOfRange.starts_with( "ERROR: " ) and OutOfRange.contains( "[1, 32]" ), OutOfRange );
        LUMEN_CHECK_EQ( InGame.Type( "Lumen.Renderer.GetSettings().PathTracing.MaxBounces" ), FString( "5" ) );
        InGame.Run( "Session:Reset()" );
    };

    Runtime::FEngineConfig Config                          = MakeHeadlessConfig( 4ULL );
    Config.RenderingConfig.Settings.PathTracing.MaxBounces = 5U;

    LUMEN_CHECK_TRUE( PlaySession( Config, Play ).Frame >= 2U );
}

} // namespace Lumen
