/**
 * @file ConsoleRegistrar.inl
 * @brief Typed half of the console registrar: value bindings and argument binding.
 */

#pragma once

#include <Console/ConsoleRegistrar.hpp>

#include <Algo/ForEach.hpp>

#include <Concepts/SameAs.hpp>

#include <Console/ConsoleArguments.hpp>

#include <Meta/Reflection.hpp>

#include <Parser/Parser.hpp>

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
                OutValues.emplace_back( InName );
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
                    TVector<FString> Accepted;
                    AppendEnumeratorNames<TValue>( Accepted );
                    return MakeUnexpected( MakeConsoleValueRefusal( Result ? std::format( "'{}' has no such value", InName )
                                                                           : std::move( Result ).Error().Message,
                                                                    Accepted ) );
                }
            }
            return Result;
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
         * @brief Binds console tokens to the fields of TArguments (see MakeConsoleArgumentDocument).
         *        Fields left out keep their default.
         */
        template <Meta::CReflected TArguments>
        Script::TScriptResult<TArguments> BindConsoleArguments ( const TSpan<const FString> InTokens,
                                                                 Script::FCallArena &InArena ) noexcept
        {
            TArguments Arguments{};
            TVector<FStringView> Fields;
            Meta::ForEachMember( Arguments, [&Fields] ( const FStringView InName, const auto & /** InField */ )
            {
                Fields.push_back( InName );
            } );

            LUMEN_EXPECT( Document, MakeConsoleArgumentDocument( InTokens, Fields ) );

            Script::TScriptResult<void> Status{};
            Meta::ForEachMember( Arguments, [&] ( const FStringView InName, auto &OutField )
            {
                const Script::FValue *const Node = Document.Find( InName );
                if ( Node != nullptr and Status )
                {
                    Status = BindConsoleField( *Node, OutField, InArena, InName );
                }
            } );
            LUMEN_TRY( std::move( Status ) );
            return Arguments;
        }

        /* */

        /**
         * @struct TConsoleVariableBinding
         * @brief Owned {self, accessors} of one console variable, erased to a raw context for the provider.
         */
        template <typename TValue, typename TSelf> struct TConsoleVariableBinding final : FModuleBinding
        {
            using FGetter = TValue ( TSelf::* )() const noexcept;
            using FSetter = Script::TScriptResult<void> ( TSelf::* )( const TValue & ) noexcept;

            TSelf *Self    = nullptr;
            FGetter Getter = nullptr;
            FSetter Setter = nullptr;
            FString Name;

            TConsoleVariableBinding ( TSelf *const InSelf,
                                      const FGetter InGetter,
                                      const FSetter InSetter,
                                      const FStringView InName ) noexcept
                : Self( InSelf ), Getter( InGetter ), Setter( InSetter ), Name( InName )
            {
                /* */
            }

            /* */

            static Script::TScriptResult<Script::FValue> Get ( void *const InContext ) noexcept
            {
                auto *Binding = static_cast<TConsoleVariableBinding *>( InContext );
                return Script::ToValue( ::Lumen::Invoke( Binding->Getter, std::as_const( *Binding->Self ) ) );
            }

            static Script::TScriptResult<void>
            Set ( void *const InContext, const Script::FValue &InValue, Script::FCallArena &InArena ) noexcept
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

            static void ListValues ( void *const /** InContext */, TVector<FString> &OutValues ) noexcept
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
        template <typename TArguments, typename TSelf> struct TConsoleCommandBinding final : FModuleBinding
        {
            using FHandler = Script::TScriptResult<FString> ( TSelf::* )( const TArguments & ) noexcept;

            TSelf *Self      = nullptr;
            FHandler Handler = nullptr;

            TConsoleCommandBinding ( TSelf *const InSelf, const FHandler InHandler ) noexcept
                : Self( InSelf ), Handler( InHandler )
            {
                /* */
            }

            /* */

            static Script::TScriptResult<Script::FValue> Execute ( void *const InContext,
                                                                   const TSpan<const FString> InTokens ) noexcept
            {
                auto *Binding = static_cast<TConsoleCommandBinding *>( InContext );

                TSelf *const Self      = Binding->Self;
                const FHandler Handler = Binding->Handler;

                Script::FCallArena Arena;
                LUMEN_EXPECT( Arguments, BindConsoleArguments<TArguments>( InTokens, Arena ) );
                LUMEN_EXPECT( Output, ::Lumen::Invoke( Handler, Self, Arguments ) );
                return Script::FValue::MakeString( std::move( Output ) );
            }
        };

        /* */

        /**
         * @struct TConsoleRawCommandBinding
         * @brief Owned {self, handler, prompt, completion} of one raw-line command, erased to a raw context.
         */
        template <typename TSelf> struct TConsoleRawCommandBinding final : FModuleBinding
        {
            using FHandler  = Script::TScriptResult<Script::FValue> ( TSelf::* )( FStringView ) noexcept;
            using FPrompt   = FString ( TSelf::* )() const noexcept;
            using FComplete = void ( TSelf::* )( FStringView, TVector<FString> & ) const noexcept;

            TSelf *Self         = nullptr;
            FHandler Handler    = nullptr;
            FPrompt Prompt      = nullptr;
            FComplete Completer = nullptr;

            TConsoleRawCommandBinding ( TSelf *const InSelf,
                                        const FHandler InHandler,
                                        const FPrompt InPrompt,
                                        const FComplete InComplete ) noexcept
                : Self( InSelf ), Handler( InHandler ), Prompt( InPrompt ), Completer( InComplete )
            {
                /* */
            }

            /* */

            static Script::TScriptResult<Script::FValue> Execute ( void *const InContext,
                                                                   const TSpan<const FString> InTokens ) noexcept
            {
                const auto *Binding = static_cast<const TConsoleRawCommandBinding *>( InContext );

                /**
                 * INFO: Copied before the call: the command may stop its module, destroying this binding.
                 */
                TSelf *const Self      = Binding->Self;
                const FHandler Handler = Binding->Handler;
                return ::Lumen::Invoke( Handler, Self, InTokens.empty() ? FStringView{} : FStringView( InTokens.front() ) );
            }

            static FString GetPrompt ( void *const InContext ) noexcept
            {
                const auto *Binding = static_cast<const TConsoleRawCommandBinding *>( InContext );
                return ::Lumen::Invoke( Binding->Prompt, std::as_const( *Binding->Self ) );
            }

            static void Complete ( void *const InContext, const FStringView InText, TVector<FString> &OutCompletions ) noexcept
            {
                const auto *Binding = static_cast<const TConsoleRawCommandBinding *>( InContext );
                ::Lumen::Invoke( Binding->Completer, std::as_const( *Binding->Self ), InText, OutCompletions );
            }
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

/**
 * Public
 */

inline Lumen::Runtime::FConsoleRegistrar::FConsoleRegistrar ( const FEngineModule::FProviderScope InScope ) noexcept
    : Scope( InScope )
{
    /* */
}

/* */

template <Lumen::Script::CMarshalable TValue, typename TSelf>
Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FConsoleRegistrar::Variable ( const FStringView InName,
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
    LUMEN_TRY( Scope.Register( ::Lumen::Topics::Console::RegisterVariable, Registration,
                               ::Lumen::Topics::Console::UnregisterOwner, EBusTopicNeed::Optional, std::move( Binding ) ) );
    return {};
}

/* */

template <Lumen::Script::CMarshalable TValue, typename TSelf>
Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FConsoleRegistrar::Variable ( const FStringView InName,
                                                                                   const FStringView InHelp,
                                                                                   TSelf *const InSelf,
                                                                                   TValue ( TSelf::*const InGetter )()
                                                                                       const noexcept,
                                                                                   const EConsoleFlags InFlags ) noexcept
{
    Script::TScriptResult<void> ( TSelf::*const ReadOnly )( const TValue & ) noexcept = nullptr;
    return Variable( InName, InHelp, InSelf, InGetter, ReadOnly, InFlags );
}

/* */

template <Lumen::Meta::CReflected TArguments, typename TSelf>
Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FConsoleRegistrar::Command (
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
    LUMEN_TRY( Scope.Register( ::Lumen::Topics::Console::RegisterCommand, Registration, ::Lumen::Topics::Console::UnregisterOwner,
                               EBusTopicNeed::Optional, std::move( Binding ) ) );
    return {};
}

/* */

template <typename TSelf>
Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FConsoleRegistrar::RawCommand (
    const FStringView InName,
    const FStringView InHelp,
    TSelf *const InSelf,
    Script::TScriptResult<Script::FValue> ( TSelf::*const InHandler )( FStringView ) noexcept,
    FString ( TSelf::*const InPrompt )() const noexcept,
    void ( TSelf::*const InComplete )( FStringView, TVector<FString> & ) const noexcept,
    const EConsoleFlags InFlags ) noexcept
{
    using FBinding = Internal::TConsoleRawCommandBinding<TSelf>;

    LUMEN_ASSERT( InSelf != nullptr and InHandler != nullptr );
    if ( InSelf == nullptr or InHandler == nullptr ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               "A console command requires an owner and a handler." );
    }

    TUniquePtr<FBinding> Binding = MakeUnique<FBinding>( InSelf, InHandler, InPrompt, InComplete );
    const FConsoleCommandRegistration Registration{
        .Name      = InName,
        .Help      = InHelp,
        .Usage     = "<text>: the rest of the line, as written",
        .Flags     = InFlags | EConsoleFlags::RawLine,
        .Context   = Binding.Get(),
        .Execute   = &FBinding::Execute,
        .GetPrompt = InPrompt != nullptr ? &FBinding::GetPrompt : nullptr,
        .Complete  = InComplete != nullptr ? &FBinding::Complete : nullptr,
    };
    LUMEN_TRY( Scope.Register( ::Lumen::Topics::Console::RegisterCommand, Registration, ::Lumen::Topics::Console::UnregisterOwner,
                               EBusTopicNeed::Optional, std::move( Binding ) ) );
    return {};
}
