/**
 * @file EngineModuleConsole.inl
 * @brief Console variable and command bindings, argument binding and registration helpers.
 */

#pragma once

#include <Engine/EngineModule.hpp>

#include <Algo/Any.hpp>
#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

#include <Concepts/ConvertibleTo.hpp>
#include <Concepts/SameAs.hpp>

#include <Meta/Reflection.hpp>

#include <Parser/Parser.hpp>
#include <Parser/ParserPath.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Internal
 */

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /** @brief Enumerators of a flag enum combine, so a value needs no name of its own. */
        template <typename TEnum>
        concept CFlagEnum = requires( TEnum InValue ) { InValue | InValue; };

        /* */

        /** @brief Appends every enumerator name of TEnum to OutValues. */
        template <typename TEnum> void AppendEnumeratorNames ( TVector<FString> &OutValues ) noexcept
        {
            Meta::ForEachEnumerator<TEnum>( [&OutValues] ( const FStringView InName, const TEnum /** InValue */ )
            {
                OutValues.emplace_back( InName  );
            } );
        }

        /* */

        /** @brief One console value: string-coerced, or an unknown enumerator refused with the accepted ones. */
        template <typename TValue>
        Script::TScriptResult<TValue>
        ConsoleValueFrom ( const Script::FValue &InValue, Script::FCallArena &InArena, const FStringView InName ) noexcept
        {
            Script::TScriptResult<TValue> Result = Script::FromValue<TValue>( InValue, InArena, InName );

            if constexpr ( std::is_enum_v<TValue> )
            {
                Bool bAccepted = static_cast<Bool>( Result );
                if constexpr ( not CFlagEnum<TValue> )
                {
                    bAccepted = bAccepted and Meta::EnumName( *Result ) != "<unknown>";
                }
                if ( not bAccepted )
                {
                    TVector<FString> Names;
                    AppendEnumeratorNames<TValue>( Names );

                    FString Message =
                        Result ? std::format( "'{}' has no such value", InName ) : std::move( Result ).Error().Message;
                    Message += " (expected one of: ";
                    Algo::ForEach( Names, [&Message, bFirst = true] ( const FString &InEnumerator ) mutable
                    {
                        Message += bFirst ? "" : ", ";
                        Message += InEnumerator;
                        bFirst = false;
                    } );
                    Message += ')';
                    return MakeUnexpected(
                        Script::FScriptError{ .Code = Script::EScriptErrorCode::TypeMismatch, .Message = std::move( Message ) } );
                }
            }
            return Result;
        }

        /* */

        /** @brief Whether InText is a "Key=Value" token whose key is a dotted identifier. */
        Bool IsNamedArgument ( const FStringView InText ) noexcept
        {
            const USize Equals = InText.find( '=' );
            if ( Equals == FStringView::npos or Equals == 0ULL )
            {
                return false;
            }
            return not Algo::AnyOf( InText.substr( 0ULL, Equals ), [] ( const AnsiChar InCharacter ) noexcept -> Bool
            {
                const Bool bIdentifier =
                    ( InCharacter >= 'a' and InCharacter <= 'z' ) or ( InCharacter >= 'A' and InCharacter <= 'Z' ) or
                    ( InCharacter >= '0' and InCharacter <= '9' ) or InCharacter == '_' or InCharacter == '.';
                return not bIdentifier;
            } );
        }

        /* */

        /**
         * @brief Fills one argument field from its node; a text refused as a string is read again as a
         *        literal, so "[1,2,3]" and "{...}" reach structured fields.
         */
        template <typename TField>
        Script::TScriptResult<void> BindConsoleField ( const Script::FValue &InNode,
                                                                     TField &OutField,
                                                                     Script::FCallArena &InArena,
                                                                     const FStringView InName ) noexcept
        {
            const Bool bText    = InNode.Kind == Parser::EValueKind::String;
            const Bool bLiteral = bText and ( InNode.Text.starts_with( '{' ) or InNode.Text.starts_with( '[' ) );

            if constexpr ( Concepts::CSameAs<TField, Script::FValue> )
            {
                OutField = bText ? Script::ParseLiteral( InNode.Text ) : InNode;
                return {};
            }
            else
            {
                Script::TScriptResult<TField> Bound = ConsoleValueFrom<TField>( InNode, InArena, InName );
                if ( not Bound and bLiteral )
                {
                    Bound = ConsoleValueFrom<TField>( Script::ParseLiteral( InNode.Text ), InArena, InName );
                }
                LUMEN_EXPECT( Value, std::move( Bound ) );
                OutField = std::move( Value );
                return {};
            }
        }

        /* */

        /**
         * @brief Binds console tokens to the fields of TArguments: "Field=Value" by name (any case,
         *        "Field.Member=Value" for nested ones), the others to the remaining fields in order.
         *        Fields left out keep their default.
         */
        template <Meta::CReflected TArguments>
        Script::TScriptResult<TArguments> BindConsoleArguments ( const TSpan<const FString> InTokens,
                                                                               Script::FCallArena &InArena ) noexcept
        {
            const auto Refuse = [] ( FString InMessage ) noexcept
            {
                return MakeUnexpected( Script::FScriptError{ .Code    = Script::EScriptErrorCode::InvalidArguments,
                                                             .Message = std::move( InMessage ) } );
            };

            TArguments Arguments{};
            TVector<FStringView> Fields;
            Meta::ForEachMember( Arguments, [&Fields] ( const FStringView InName, const auto & /** InField */ )
            {
                Fields.push_back( InName );
            } );

            TVector<FString> Named;
            TVector<FStringView> Positionals;
            FString UnknownName;
            Algo::ForEach( InTokens, [&] ( const FString &InToken )
            {
                const FStringView Token = InToken;
                if ( not IsNamedArgument( Token ) )
                {
                    Positionals.push_back( Token );
                    return;
                }

                const USize KeyEnd     = Token.find_first_of( ".=" );
                const FStringView Head = Token.substr( 0ULL, KeyEnd );
                const auto Field       = Algo::FindIfOrNone( Fields, [Head] ( const FStringView InField ) noexcept -> Bool
                {
                    return EqualsIgnoreCase( InField, Head );
                } );
                if ( not Field )
                {
                    UnknownName = FString( Token.substr( 0ULL, Token.find( '=' ) ) );
                    return;
                }

                /**
                 * NOTE: Rewritten with the field's spelling, so that casings of one name collapse.
                 */
                FString Canonical( *Field );
                Canonical += Token.substr( KeyEnd );
                Named.push_back( std::move( Canonical ) );
            } );
            if ( not UnknownName.empty() )
            {
                return Refuse( std::format( "unknown argument '{}'", UnknownName ) );
            }

            const TVector<FStringView> Assignments( Named.begin(), Named.end() );
            Parser::TParseResult<Script::FValue> Document = Parser::ReadAssignments( Assignments );
            if ( not Document )
            {
                return Refuse( Document.Error().ToString() );
            }

            USize Position = 0ULL;
            Algo::ForEach( Fields, [&] ( const FStringView InField )
            {
                if ( Position < Positionals.size() and not Document->HasKey( InField ) )
                {
                    Document->Append( FString( InField ), Script::FValue::MakeString( FString( Positionals[Position] ) ) );
                    ++Position;
                }
            } );
            if ( Position < Positionals.size() )
            {
                return Refuse( std::format( "too many arguments, from '{}'", Positionals[Position] ) );
            }

            Script::TScriptResult<void> Status{};
            Meta::ForEachMember( Arguments, [&] ( const FStringView InName, auto &OutField )
            {
                const Script::FValue *const Node = Document->Find( InName );
                if ( Node != nullptr and Status )
                {
                    Status = BindConsoleField( *Node, OutField, InArena, InName );
                }
            } );
            LUMEN_TRY( std::move( Status ) );
            return Arguments;
        }

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

/**
 * @struct TConsoleVariableBinding
 * @brief Owned {self, accessors} of one console variable, erased to a raw context for the provider.
 */
template <typename TValue, typename TSelf>
struct Lumen::Runtime::Internal::TConsoleVariableBinding final : Lumen::Runtime::Internal::FModuleBinding
{
    using FGetter = TValue ( TSelf::* )() const noexcept;
    using FSetter = Lumen::Script::TScriptResult<void> ( TSelf::* )( const TValue & ) noexcept;

    TSelf *Self    = nullptr;
    FGetter Getter = nullptr;
    FSetter Setter = nullptr;
    Lumen::FString Name;

    TConsoleVariableBinding ( TSelf *const InSelf,
                              const FGetter InGetter,
                              const FSetter InSetter,
                              const Lumen::FStringView InName ) noexcept
        : Self( InSelf ), Getter( InGetter ), Setter( InSetter ), Name( InName )
    {
        /* */
    }

    /* */

    static Lumen::Script::TScriptResult<Lumen::Script::FValue> Get ( void *const InContext ) noexcept
    {
        auto *Binding = static_cast<TConsoleVariableBinding *>( InContext );
        return Lumen::Script::ToValue( ::Lumen::Invoke( Binding->Getter, std::as_const( *Binding->Self ) ) );
    }

    static Lumen::Script::TScriptResult<void>
    Set ( void *const InContext, const Lumen::Script::FValue &InValue, Lumen::Script::FCallArena &InArena ) noexcept
    {
        auto *Binding = static_cast<TConsoleVariableBinding *>( InContext );

        /**
         * INFO: Copied before the call: the setter may stop its module, destroying this binding.
         */
        TSelf *const Self    = Binding->Self;
        const FSetter Setter = Binding->Setter;
        LUMEN_EXPECT( Value, ConsoleValueFrom<TValue>( InValue, InArena, Binding->Name ) );
        return ::Lumen::Invoke( Setter, Self, Value );
    }

    static void ListValues ( void *const /** InContext */, Lumen::TVector<Lumen::FString> &OutValues ) noexcept
    {
        if constexpr ( std::is_enum_v<TValue> )
        {
            AppendEnumeratorNames<TValue>( OutValues );
        }
    }
};

/* */

/**
 * @struct TConsoleCommandBinding
 * @brief Owned {self, handler} of one console command, erased to a raw context for the provider.
 */
template <typename TArguments, typename TSelf>
struct Lumen::Runtime::Internal::TConsoleCommandBinding final : Lumen::Runtime::Internal::FModuleBinding
{
    using FHandler = Lumen::Script::TScriptResult<Lumen::FString> ( TSelf::* )( const TArguments & ) noexcept;

    TSelf *Self      = nullptr;
    FHandler Handler = nullptr;

    TConsoleCommandBinding ( TSelf *const InSelf, const FHandler InHandler ) noexcept : Self( InSelf ), Handler( InHandler )
    {
        /* */
    }

    /* */

    static Lumen::Script::TScriptResult<Lumen::Script::FValue>
    Execute ( void *const InContext, const Lumen::TSpan<const Lumen::FString> InTokens ) noexcept
    {
        auto *Binding = static_cast<TConsoleCommandBinding *>( InContext );

        TSelf *const Self      = Binding->Self;
        const FHandler Handler = Binding->Handler;

        Lumen::Script::FCallArena Arena;
        LUMEN_EXPECT( Arguments, BindConsoleArguments<TArguments>( InTokens, Arena ) );
        LUMEN_EXPECT( Output, ::Lumen::Invoke( Handler, Self, Arguments ) );
        return Lumen::Script::FValue::MakeString( std::move( Output ) );
    }
};

/**
 * Public
 */

template <Lumen::Script::CMarshalable TValue, typename TSelf>
Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineModule::RegisterConsoleVariable (
    const FStringView InName,
    const FStringView InHelp,
    TSelf *const InSelf,
    TValue ( TSelf::*const InGetter )() const noexcept,
    Script::TScriptResult<void> ( TSelf::*const InSetter )( const TValue & ) noexcept,
    const EConsoleFlags InFlags ) noexcept
{
    using FBinding = Internal::TConsoleVariableBinding<TValue, TSelf>;

    LUMEN_ASSERT( InSelf != nullptr and InGetter != nullptr );
    if ( InSelf == nullptr or InGetter == nullptr ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               "A console variable requires an owner and a getter." );
    }

    TUniquePtr<FBinding> Binding = MakeUnique<FBinding>( InSelf, InGetter, InSetter, InName );
    const FConsoleVariableRegistration Registration{
        .Name       = InName,
        .Help       = InHelp,
        .TypeName   = Meta::TypeName<TValue>(),
        .Flags      = InFlags,
        .Context    = Binding.Get(),
        .Get        = &FBinding::Get,
        .Set        = InSetter != nullptr ? &FBinding::Set : nullptr,
        .ListValues = std::is_enum_v<TValue> ? &FBinding::ListValues : nullptr,
    };
    return RegisterConsoleEntry( ::Lumen::Topics::Console::RegisterVariable, Registration, std::move( Binding ) );
}

/* */

template <Lumen::Script::CMarshalable TValue, typename TSelf>
Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineModule::RegisterConsoleVariable ( const FStringView InName,
                                                         const FStringView InHelp,
                                                         TSelf *const InSelf,
                                                         TValue ( TSelf::*const InGetter )() const noexcept,
                                                         const EConsoleFlags InFlags ) noexcept
{
    Script::TScriptResult<void> ( TSelf::*const ReadOnly )( const TValue & ) noexcept = nullptr;
    return RegisterConsoleVariable( InName, InHelp, InSelf, InGetter, ReadOnly, InFlags );
}

/* */

template <Lumen::Meta::CReflected TArguments, typename TSelf>
Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineModule::RegisterConsoleCommand (
    const FStringView InName,
    const FStringView InHelp,
    TSelf *const InSelf,
    Script::TScriptResult<FString> ( TSelf::*const InHandler )( const TArguments & ) noexcept,
    const EConsoleFlags InFlags ) noexcept
{
    using FBinding = Internal::TConsoleCommandBinding<TArguments, TSelf>;

    LUMEN_ASSERT( InSelf != nullptr and InHandler != nullptr );
    if ( InSelf == nullptr or InHandler == nullptr ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               "A console command requires an owner and a handler." );
    }

    TUniquePtr<FBinding> Binding = MakeUnique<FBinding>( InSelf, InHandler );
    const FConsoleCommandRegistration Registration{
        .Name    = InName,
        .Help    = InHelp,
        .Usage   = Parser::BuildCommandLineHelp( TArguments{}, "" ),
        .Flags   = InFlags,
        .Context = Binding.Get(),
        .Execute = &FBinding::Execute,
    };
    return RegisterConsoleEntry( ::Lumen::Topics::Console::RegisterCommand, Registration, std::move( Binding ) );
}

/* */

template <typename TRegistration>
Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineModule::RegisterConsoleEntry ( const TBusRequestTopic<TRegistration, TRuntimeResult<void>> &InTopic,
                                                      const TRegistration &InRegistration,
                                                      TUniquePtr<Internal::FModuleBinding> InBinding ) noexcept
{
    /**
     * INFO: The binding outlives the provider's entry: releases are sent before bindings die, and
     *       a refused or degraded registration keeps no reference to it.
     */
    LUMEN_EXPECT( bRegistered, RegisterWithProvider( InTopic, InRegistration, ::Lumen::Topics::Console::UnregisterOwner,
                                                     EBusTopicNeed::Optional ) );
    if ( bRegistered )
    {
        Bindings.emplace_back( std::move( InBinding ) );
    }
    return {};
}
