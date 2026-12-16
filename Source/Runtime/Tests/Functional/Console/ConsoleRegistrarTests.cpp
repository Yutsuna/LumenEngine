/**
 * @file ConsoleRegistrarTests.cpp
 * @brief Functional tests for console variables and commands registered through FConsoleRegistrar.
 */

#include <Console/ConsoleRegistrar.hpp>
#include <Tests/UnitTest.hpp>

#include <Algo/Find.hpp>

namespace Lumen
{

namespace
{

    enum class ETestTechnique : UInt8
    {
        Raster,
        PathTracing,
    };

    struct FTestArguments final
    {
        FString Target;
        Float32 Size  = 1.0F;
        Bool bVerbose = false;
        TVector<Int32> Offsets;
    };

    /** @brief Stands for the console provider: keeps what modules register and drops it on release. */
    class FConsoleStub final : public Runtime::FEngineModule
    {
    public:

        struct FVariable final
        {
            FString Owner;
            FString Name;
            FConsoleVariableRegistration Registration;
        };

        struct FCommand final
        {
            FString Owner;
            FString Name;
            FConsoleCommandRegistration Registration;
        };

        explicit FConsoleStub ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Console" )
        {
            /* */
        }

        TVector<FVariable> Variables;
        TVector<FCommand> Commands;
        UInt32 ReleaseCount = 0U;
        Bool bRefuse        = false;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( Topics::Console::RegisterVariable, this, &FConsoleStub::OnRegisterVariable );
            Respond( Topics::Console::RegisterCommand, this, &FConsoleStub::OnRegisterCommand );
            Subscribe( Topics::Console::UnregisterOwner, this, &FConsoleStub::OnUnregister );
            return {};
        }

    private:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegisterVariable ( const Runtime::FBusRequestContext &InContext,
                                                                         const FConsoleVariableRegistration &InRequest ) noexcept
        {
            if ( bRefuse )
            {
                return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::WiringError, "Taken." );
            }
            Variables.push_back(
                { .Owner = FString( InContext.Caller ), .Name = FString( InRequest.Name ), .Registration = InRequest } );
            return {};
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegisterCommand ( const Runtime::FBusRequestContext &InContext,
                                                                        const FConsoleCommandRegistration &InRequest ) noexcept
        {
            Commands.push_back(
                { .Owner = FString( InContext.Caller ), .Name = FString( InRequest.Name ), .Registration = InRequest } );
            return {};
        }

        void OnUnregister ( const FServiceOwnerRelease &InOwner ) noexcept
        {
            ++ReleaseCount;
            std::erase_if( Variables, [&InOwner] ( const FVariable &InEntry )
            {
                return InEntry.Owner == InOwner.Owner;
            } );
            std::erase_if( Commands, [&InOwner] ( const FCommand &InEntry )
            {
                return InEntry.Owner == InOwner.Owner;
            } );
        }
    };

    /* */

    class FConsoleClient final : public Runtime::FEngineModule
    {
    public:

        explicit FConsoleClient ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Client" )
        {
            /* */
        }

        Float32 Speed            = 2.0F;
        ETestTechnique Technique = ETestTechnique::Raster;
        FTestArguments Last;
        Runtime::TRuntimeResult<void> Registration{};

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Registration = Register();
            return {};
        }

    private:

        [[nodiscard]] Runtime::TRuntimeResult<void> Register () noexcept
        {
            Runtime::FConsoleRegistrar Console{ GetProviderScope() };
            LUMEN_TRY( Console.Variable( "Client.Speed", "Speed.", this, &FConsoleClient::GetSpeed, &FConsoleClient::SetSpeed,
                                         EConsoleFlags::Cheat ) );
            LUMEN_TRY( Console.Variable( "Client.Technique", "Technique.", this, &FConsoleClient::GetTechnique,
                                         &FConsoleClient::SetTechnique ) );
            LUMEN_TRY( Console.Variable( "Client.Fixed", "Read-only.", this, &FConsoleClient::GetSpeed ) );
            LUMEN_TRY( Console.Command( "spawn", "Spawns.", this, &FConsoleClient::OnSpawn ) );
            return {};
        }

        [[nodiscard]] Float32 GetSpeed () const noexcept
        {
            return Speed;
        }

        [[nodiscard]] Script::TScriptResult<void> SetSpeed ( const Float32 &InValue ) noexcept
        {
            Speed = InValue;
            return {};
        }

        [[nodiscard]] ETestTechnique GetTechnique () const noexcept
        {
            return Technique;
        }

        [[nodiscard]] Script::TScriptResult<void> SetTechnique ( const ETestTechnique &InValue ) noexcept
        {
            Technique = InValue;
            return {};
        }

        [[nodiscard]] Script::TScriptResult<FString> OnSpawn ( const FTestArguments &InArguments ) noexcept
        {
            Last = InArguments;
            return FString( "spawned " ) + InArguments.Target;
        }
    };

    /* */

    struct FConsoleFixture
    {
        Runtime::FEngineBus Bus;
        FConsoleStub Console{ Bus };
        FConsoleClient Client{ Bus };
        Script::FCallArena Arena;

        [[nodiscard]] Bool Start () noexcept
        {
            return Console.OnStart().HasValue() and Client.OnStart().HasValue() and Client.Registration.HasValue() and
                   Console.Variables.size() == 3ULL and Console.Commands.size() == 1ULL;
        }

        [[nodiscard]] Script::TScriptResult<void> Set ( const USize InVariable, const FStringView InText ) noexcept
        {
            const FConsoleVariableRegistration &Registration = Console.Variables[InVariable].Registration;
            return Registration.Set( Registration.Context, Script::FValue::MakeString( FString( InText ) ), Arena );
        }

        [[nodiscard]] Script::TScriptResult<Script::FValue> Execute ( const TVector<FString> &InTokens ) noexcept
        {
            const FConsoleCommandRegistration &Registration = Console.Commands[0ULL].Registration;
            return Registration.Execute( Registration.Context, InTokens );
        }
    };

    [[nodiscard]] Bool Mentions ( const Script::FScriptError &InError, const FStringView InText ) noexcept
    {
        return InError.Message.find( InText ) != FString::npos;
    }

} // namespace

LUMEN_TEST( FConsoleRegistrar_Variable, ReadsAndWritesThroughMarshaling )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Start() );

    const FConsoleVariableRegistration &Speed = Fixture.Console.Variables[0ULL].Registration;
    LUMEN_CHECK_TRUE( Speed.Flags == EConsoleFlags::Cheat );
    LUMEN_CHECK_TRUE( Speed.TypeName == Meta::TypeName<Float32>() );
    LUMEN_CHECK_TRUE( Speed.ListValues == nullptr );

    LUMEN_CHECK_HAS_VALUE( Fixture.Set( 0ULL, "7.5" ) );
    LUMEN_CHECK_EQ( Fixture.Client.Speed, 7.5F );

    const Script::TScriptResult<Script::FValue> Read = Speed.Get( Speed.Context );
    LUMEN_CHECK_HAS_VALUE( Read );
    LUMEN_CHECK_EQ( Read->Real, 7.5 );

    const Script::TScriptResult<void> Refused = Fixture.Set( 0ULL, "fast" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Code == Script::EScriptErrorCode::TypeMismatch );
    LUMEN_CHECK_TRUE( Mentions( Refused.Error(), "Client.Speed" ) );

    LUMEN_CHECK_TRUE( Fixture.Console.Variables[2ULL].Registration.Set == nullptr );
}

LUMEN_TEST( FConsoleRegistrar_Variable, EnumRefusalsListTheAcceptedValues )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Start() );

    LUMEN_CHECK_HAS_VALUE( Fixture.Set( 1ULL, "pathtracing" ) );
    LUMEN_CHECK_TRUE( Fixture.Client.Technique == ETestTechnique::PathTracing );

    for ( const FStringView Text : { FStringView( "Vector" ), FStringView( "42" ) } )
    {
        const Script::TScriptResult<void> Refused = Fixture.Set( 1ULL, Text );
        LUMEN_CHECK_HAS_ERROR( Refused );
        LUMEN_CHECK_TRUE( Mentions( Refused.Error(), "expected one of: Raster, PathTracing" ) );
    }
    LUMEN_CHECK_TRUE( Fixture.Client.Technique == ETestTechnique::PathTracing );

    const FConsoleVariableRegistration &Technique = Fixture.Console.Variables[1ULL].Registration;
    TVector<FString> Values;
    Technique.ListValues( Technique.Context, Values );
    LUMEN_CHECK_EQ( Values.size(), 2ULL );
}

LUMEN_TEST( FConsoleRegistrar_Command, BindsNamedAndPositionalArguments )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Start() );

    const Script::TScriptResult<Script::FValue> Answer = Fixture.Execute( { "size=3", "Box", "true", "Offsets=[1,2]" } );
    LUMEN_CHECK_HAS_VALUE( Answer );
    LUMEN_CHECK_TRUE( Answer->Text == "spawned Box" );
    LUMEN_CHECK_EQ( Fixture.Client.Last.Size, 3.0F );
    LUMEN_CHECK_TRUE( Fixture.Client.Last.bVerbose );
    LUMEN_CHECK_EQ( Fixture.Client.Last.Offsets.size(), 2ULL );

    LUMEN_CHECK_HAS_VALUE( Fixture.Execute( { "[not json" } ) );
    LUMEN_CHECK_TRUE( Fixture.Client.Last.Target == "[not json" );
    LUMEN_CHECK_EQ( Fixture.Client.Last.Size, 1.0F );

    const FString &Usage = Fixture.Console.Commands[0ULL].Registration.Usage;
    LUMEN_CHECK_TRUE( Usage.find( "  Size <" ) != FString::npos );
    LUMEN_CHECK_TRUE( Usage.find( "--" ) == FString::npos );
}

LUMEN_TEST( FConsoleRegistrar_Command, RefusesUnknownExcessAndMistypedArguments )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Start() );

    const Script::TScriptResult<Script::FValue> Unknown = Fixture.Execute( { "Sizz=3" } );
    LUMEN_CHECK_HAS_ERROR( Unknown );
    LUMEN_CHECK_TRUE( Unknown.Error().Code == Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_TRUE( Mentions( Unknown.Error(), "Sizz" ) );

    const Script::TScriptResult<Script::FValue> Excess = Fixture.Execute( { "a", "2", "false", "[]", "extra" } );
    LUMEN_CHECK_HAS_ERROR( Excess );
    LUMEN_CHECK_TRUE( Mentions( Excess.Error(), "extra" ) );

    const Script::TScriptResult<Script::FValue> Mistyped = Fixture.Execute( { "Offsets=[1,\"x\"]" } );
    LUMEN_CHECK_HAS_ERROR( Mistyped );
    LUMEN_CHECK_TRUE( Mentions( Mistyped.Error(), "Offsets[1]" ) );
}

LUMEN_TEST( FConsoleRegistrar_Registration, ReleasedOnceOnStop )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Start() );

    Fixture.Client.OnStop();
    LUMEN_CHECK_EQ( Fixture.Console.ReleaseCount, 1U );
    LUMEN_CHECK_EQ( Fixture.Console.Variables.size(), 0ULL );
    LUMEN_CHECK_EQ( Fixture.Console.Commands.size(), 0ULL );
}

LUMEN_TEST( FConsoleRegistrar_Registration, RefusalIsReturnedAndAbsentConsoleIsIgnored )
{
    Runtime::FEngineBus Headless;
    FConsoleClient Alone{ Headless };
    LUMEN_CHECK_HAS_VALUE( Alone.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Alone.Registration );

    Runtime::FEngineBus Bus;
    FConsoleStub Console{ Bus };
    Console.bRefuse = true;
    FConsoleClient Client{ Bus };
    LUMEN_CHECK_HAS_VALUE( Console.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
    LUMEN_CHECK_HAS_ERROR( Client.Registration );
}

} // namespace Lumen
