/**
 * @file LuaTestSupport.hpp
 * @brief What the Lua backend tests share: an engine side serving one topic of each contract, and a fixture that
 *        builds Lua contexts over a live bus.
 */

#pragma once

#include <Filesystem/MemoryFileSystem.hpp>

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>

#include <Lua/LuaContext.hpp>
#include <Lua/LuaLanguage.hpp>

#include <Memory/SharedPtr.hpp>

#include <Script/ScriptMarshal.hpp>
#include <Script/ScriptValue.hpp>

#include <Scripting/ScriptApi.hpp>

#include <String/String.hpp>

#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace Tests
{

    struct FDoubleRequest final
    {
        Int32 Value = 0;
    };

    struct FDoubleReply final
    {
        Int32 Doubled = 0;
    };

    struct FNote final
    {
        FString Text;
    };

    struct FPing final
    {
        Int32 Count = 0;
    };

    struct FEcho final
    {
        FString Text;
        TVector<Float64> Numbers;
        Int32 Count = 0;
    };

    struct FMakeCounter final
    {
        Int32 Start = 0;
    };

    /** @brief A lease-like object: copies share the total. */
    struct FCounter final
    {
        TSharedPtr<Int32> Total;

        [[nodiscard]] Int32 Add ( const Int32 InAmount ) noexcept
        {
            *Total += InAmount;
            return *Total;
        }

        [[nodiscard]] Script::TScriptResult<void> Fail () const noexcept
        {
            return MakeUnexpected(
                Script::FScriptError{ .Code = Script::EScriptErrorCode::Rejected, .Message = "refused by the counter" } );
        }
    };

} // namespace Tests

namespace Script
{

    template <> struct TObjectTraits<Tests::FCounter>
    {
        static constexpr FStringView Name = "Counter";

        static constexpr TArray<FMethod, 2U> Methods{
            MakeMethod<Tests::FCounter, &Tests::FCounter::Add>( "Add" ),
            MakeMethod<Tests::FCounter, &Tests::FCounter::Fail>( "Fail" ),
        };
    };

} // namespace Script

namespace Tests
{

    inline constexpr Runtime::TBusRequestTopic<FDoubleRequest, FDoubleReply> DoubleTopic = { .Name = "Tests.Double" };
    inline constexpr Runtime::TBusCommandTopic<FNote> NoteTopic                          = { .Name = "Tests.Note" };
    inline constexpr Runtime::TBusEventTopic<FPing> PingTopic                            = { .Name = "Tests.Ping" };
    inline constexpr Runtime::TBusRequestTopic<FEcho, FEcho> EchoTopic                   = { .Name = "Tests.Echo" };
    inline constexpr Runtime::TBusRequestTopic<FMakeCounter, FCounter> CounterTopic      = { .Name = "Tests.MakeCounter" };

    /** @brief The engine side: a module serving one topic of each contract. */
    class FLuaProvider final : public Runtime::FEngineModule
    {
    public:

        explicit FLuaProvider ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Provider" )
        {
            /* */
        }

        void Ping ( const Int32 InCount ) noexcept
        {
            Publish( PingTopic, FPing{ .Count = InCount } );
        }

        FString LastNote;
        FString LastCaller;
        TSharedPtr<Int32> LastTotal; /**< The counter the last request made: its reference count tells who still holds it. */

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( DoubleTopic, this, &FLuaProvider::OnDouble );
            Respond( EchoTopic, this, &FLuaProvider::OnEcho );
            Respond( CounterTopic, this, &FLuaProvider::OnMakeCounter );
            Advertise( NoteTopic );
            Subscribe( NoteTopic, this, &FLuaProvider::OnNote );
            Advertise( PingTopic );
            return {};
        }

    private:

        [[nodiscard]] FDoubleReply OnDouble ( const Runtime::FBusRequestContext &InContext,
                                              const FDoubleRequest &InRequest ) noexcept
        {
            LastCaller = FString( InContext.Caller );
            return FDoubleReply{ .Doubled = InRequest.Value * 2 };
        }

        [[nodiscard]] FEcho OnEcho ( const Runtime::FBusRequestContext &, const FEcho &InRequest ) noexcept
        {
            return InRequest;
        }

        [[nodiscard]] FCounter OnMakeCounter ( const Runtime::FBusRequestContext &, const FMakeCounter &InRequest ) noexcept
        {
            LastTotal = MakeShared<Int32>( InRequest.Start );
            return FCounter{ .Total = LastTotal };
        }

        void OnNote ( const FNote &InNote ) noexcept
        {
            LastNote = InNote.Text;
        }
    };

    /** @brief A bus with the provider, the language and the files the contexts read their scripts from. */
    class FLuaFixture final
    {
    public:

        explicit FLuaFixture ( Scripting::FScriptPermissions InPermissions = Scripting::FScriptPermissions::AllowEverything() )
            : Permissions( std::move( InPermissions ) )
        {
            LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );
            Language.SetOutputHandler( [this] ( const FStringView InContext, const FStringView InText ) noexcept
            {
                Printed.push_back( FString( InContext ) + ": " + FString( InText ) );
            } );
        }

        ~FLuaFixture ()
        {
            Context.Reset();
            Provider.OnStop();
        }

        FLuaFixture ( const FLuaFixture & )           = delete;
        FLuaFixture &operator=( const FLuaFixture & ) = delete;

        /** @brief A context with the API installed, named `Test`, searching `Mod` then `Std`. */
        Scripting::IScriptContext &Make ( const UInt64 InInstructionBudget = 0ULL, const USize InMemoryBudget = 0ULL )
        {
            Scripting::FScriptContextDesc Desc;
            Desc.Name              = "Test";
            Desc.SearchRoots       = { "Mod", "Std" };
            Desc.FileSystem        = &Files;
            Desc.InstructionBudget = InInstructionBudget;
            Desc.MemoryBudgetBytes = InMemoryBudget;

            auto Created = Language.CreateContext( Desc );
            LUMEN_CHECK_HAS_VALUE( Created );
            Context = std::move( *Created );

            TSharedRef<Scripting::FScriptApi> Shared = MakeShared<Scripting::FScriptApi>( Bus, "Mod.Test", Permissions );
            Api                                      = Shared;
            LUMEN_CHECK_HAS_VALUE( Context->InstallApi( Shared ) );
            return *Context;
        }

        /** @brief Executes InSource and checks it succeeded. */
        TVector<Script::FValue> Run ( const FStringView InSource )
        {
            auto Results = Context->Execute( InSource, "test.lua" );
            LUMEN_CHECK_HAS_VALUE( Results );
            return Results ? std::move( *Results ) : TVector<Script::FValue>{};
        }

        Runtime::FEngineBus Bus;
        FLuaProvider Provider{ Bus };
        Lua::FLuaLanguage Language;
        Filesystem::FMemoryFileSystem Files;
        Scripting::FScriptPermissions Permissions;
        TSharedPtr<Scripting::FScriptApi> Api;
        TUniquePtr<Scripting::IScriptContext> Context;
        TVector<FString> Printed;
    };

    [[nodiscard]] inline Bool IsInteger ( const Script::FValue &InValue, const Int64 InExpected ) noexcept
    {
        const UInt64 Magnitude = InExpected < 0 ? 0ULL - static_cast<UInt64>( InExpected ) : static_cast<UInt64>( InExpected );
        return InValue.Kind == Parser::EValueKind::Integer and InValue.Magnitude == Magnitude and
               InValue.bNegative == ( InExpected < 0 );
    }

} // namespace Tests

} // namespace Lumen
