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

namespace Lumen
{

namespace Tests
{

    /**
     * @class FFakeContext
     * @brief One fake environment.
     */
    class FFakeContext final : public Scripting::IScriptContext
    {
    public:

        explicit FFakeContext ( Scripting::FScriptContextDesc InDesc ) : Desc( std::move( InDesc ) )
        {
            /* */
        }

        [[nodiscard]] Script::TScriptResult<TVector<Script::FValue>> Execute ( const FStringView InSource,
                                                                               const FStringView InChunkName ) noexcept override
        {
            LastChunkName = FString( InChunkName );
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

        [[nodiscard]] Bool HasHook ( const FStringView InName ) const noexcept override
        {
            return InName == "OnLoad";
        }

        [[nodiscard]] Script::TScriptResult<Script::FValue>
        CallHook ( const FStringView InName, const TSpan<const Script::FValue> InArguments ) noexcept override
        {
            if ( not HasHook( InName ) )
            {
                return MakeUnexpected(
                    Script::FScriptError{ .Code = Script::EScriptErrorCode::UnknownName, .Message = "no such hook" } );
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
            return TUniquePtr<Scripting::IScriptContext>( MakeUnique<FFakeContext>( InDesc ) );
        }

        UInt32 CreatedContexts = 0U;

    private:

        FString Name;
        TArray<FStringView, 1U> Extensions;
    };

} // namespace Tests

} // namespace Lumen
