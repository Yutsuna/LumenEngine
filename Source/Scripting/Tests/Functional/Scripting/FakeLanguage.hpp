/**
 * @file FakeLanguage.hpp
 * @brief A language with no VM, for tests: proves the abstraction does not depend on one.
 * @details A chunk is `<Topic> <literal>`: it calls that API function through the installed API and returns the reply.
 *          A hook is a name the test declares; calling it answers the number of arguments it received.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <Script/ScriptMarshal.hpp>

#include <Scripting/ScriptLanguage.hpp>

#include <String/String.hpp>

#include <Templates/Array.hpp>
#include <Templates/Function.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Tests
{

    /**
     * @struct FFakeLog
     * @brief What the contexts of one fake language did, and which hooks they define.
     */
    struct FFakeLog final
    {
        TVector<FString> Calls;                /**< `exec <source>`, `hook <name>`, `destroyed <context>`, in order. */
        TVector<FString> Hooks{ "OnLoad" };    /**< The hooks every context defines. */
        FString FailingHook;                   /**< Calling this hook fails. */
        TFunction<void( FStringView )> OnHook; /**< Side effect run inside CallHook, after logging the call. */

        [[nodiscard]] UInt32 Count ( const FStringView InCall ) const noexcept
        {
            UInt32 Total = 0U;
            for ( const FString &Call : Calls )
            {
                Total += Call == InCall ? 1U : 0U;
            }
            return Total;
        }
    };

    /**
     * @class FFakeContext
     * @brief One fake environment.
     */
    class FFakeContext final : public Scripting::IScriptContext
    {
    public:

        explicit FFakeContext ( Scripting::FScriptContextDesc InDesc, FFakeLog *const InLog = nullptr )
            : Desc( std::move( InDesc ) ), Log( InLog )
        {
            /* */
        }

        ~FFakeContext () noexcept override
        {
            if ( Log != nullptr )
            {
                Log->Calls.push_back( FString( "destroyed " ) + Desc.Name );
            }
        }

        [[nodiscard]] Script::TScriptResult<TVector<Script::FValue>> Execute ( const FStringView InSource,
                                                                               const FStringView InChunkName ) noexcept override
        {
            LastChunkName = FString( InChunkName );
            if ( Log != nullptr )
            {
                Log->Calls.push_back( FString( "exec " ) + FString( InSource ) );
            }
            if ( InSource.starts_with( "fail" ) )
            {
                return MakeUnexpected(
                    Script::FScriptError{ .Code = Script::EScriptErrorCode::RuntimeError, .Message = "script failed" } );
            }
            if ( not Api )
            {
                return MakeUnexpected(
                    Script::FScriptError{ .Code = Script::EScriptErrorCode::Unavailable, .Message = "no API installed" } );
            }

            const USize Space       = InSource.find( ' ' );
            const FStringView Topic = Space == FStringView::npos ? InSource : InSource.substr( 0U, Space );
            const Script::FValue Payload =
                Space == FStringView::npos ? Script::FValue::MakeNull() : Script::ParseLiteral( InSource.substr( Space + 1U ) );

            Script::FCallArena Arena;
            LUMEN_EXPECT( Reply, Api->Call( Topic, Payload, Arena ) );
            TVector<Script::FValue> Results;
            Results.push_back( std::move( Reply ) );
            return Results;
        }

        /** @brief The fake language has no expressions: a chunk is a chunk. */
        [[nodiscard]] Script::TScriptResult<TVector<Script::FValue>> Evaluate ( const FStringView InSource,
                                                                                const FStringView InChunkName ) noexcept override
        {
            return Execute( InSource, InChunkName );
        }

        [[nodiscard]] Bool HasHook ( const FStringView InName ) const noexcept override
        {
            if ( Log == nullptr )
            {
                return InName == "OnLoad";
            }
            for ( const FString &Hook : Log->Hooks )
            {
                if ( Hook == InName )
                {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] Script::TScriptResult<Script::FValue>
        CallHook ( const FStringView InName, const TSpan<const Script::FValue> InArguments ) noexcept override
        {
            if ( not HasHook( InName ) )
            {
                return MakeUnexpected(
                    Script::FScriptError{ .Code = Script::EScriptErrorCode::UnknownName, .Message = "no such hook" } );
            }
            if ( Log != nullptr )
            {
                Log->Calls.push_back( FString( "hook " ) + FString( InName ) );
                if ( Log->OnHook )
                {
                    Log->OnHook( InName );
                }
                if ( Log->FailingHook == InName )
                {
                    return MakeUnexpected(
                        Script::FScriptError{ .Code = Script::EScriptErrorCode::RuntimeError, .Message = "hook failed" } );
                }
            }
            return Script::FValue::MakeInteger( static_cast<UInt64>( InArguments.size() ), false );
        }

        [[nodiscard]] Script::TScriptResult<void> InstallApi ( TSharedRef<const Scripting::FScriptApi> InApi ) noexcept override
        {
            Api = InApi;
            return {};
        }

        Scripting::FScriptContextDesc Desc;
        FString LastChunkName;
        TSharedPtr<const Scripting::FScriptApi> Api;
        FFakeLog *Log = nullptr;
    };

    /**
     * @class FFakeLanguage
     * @brief A language named and extended as the test wants.
     */
    class FFakeLanguage final : public Scripting::IScriptLanguage
    {
    public:

        FFakeLanguage ( const FStringView InName, const FStringView InExtension ) : Name( InName ), Extensions{ InExtension }
        {
            /* */
        }

        [[nodiscard]] FStringView GetName () const noexcept override
        {
            return Name;
        }

        [[nodiscard]] TSpan<const FStringView> GetExtensions () const noexcept override
        {
            return Extensions;
        }

        [[nodiscard]] Script::TScriptResult<TUniquePtr<Scripting::IScriptContext>>
        CreateContext ( const Scripting::FScriptContextDesc &InDesc ) noexcept override
        {
            ++CreatedContexts;
            return TUniquePtr<Scripting::IScriptContext>( MakeUnique<FFakeContext>( InDesc, &Log ) );
        }

        UInt32 CreatedContexts = 0U;
        FFakeLog Log;

    private:

        FString Name;
        TArray<FStringView, 1U> Extensions;
    };

} // namespace Tests

} // namespace Lumen
