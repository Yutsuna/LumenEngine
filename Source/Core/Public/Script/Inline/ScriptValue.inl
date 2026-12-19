/**
 * @file ScriptValue.inl
 * @brief Script objects inline implementation.
 */

#pragma once

#include <Script/ScriptValue.hpp>

#include <format>

/**
 * Private
 */

namespace Lumen
{

namespace Script
{

    namespace Internal
    {

        template <CScriptObject TObject> [[nodiscard]] consteval TSpan<const FMethod> MethodsOf () noexcept
        {
            if constexpr ( requires { TObjectTraits<TObject>::Methods; } )
            {
                return TObjectTraits<TObject>::Methods;
            }
            else
            {
                return {};
            }
        }

        template <CScriptObject TObject>
        inline constexpr FObjectType ObjectTypeOf{
            .Name      = TObjectTraits<TObject>::Name,
            .TypeToken = FHash::TypeHash<TObject>(),
            .Methods   = MethodsOf<TObject>(),
        };

        /**
         * @class TScriptObject
         * @brief The holder behind a FScriptObject whose token is TObject's.
         */
        template <CScriptObject TObject> class TScriptObject final : public FScriptObject
        {
        public:

            explicit TScriptObject ( TObject InInstance ) noexcept
                : FScriptObject( ObjectTypeOf<TObject> ), Instance( std::move( InInstance ) )
            {
                /* */
            }

            [[nodiscard]] void *GetInstance () noexcept override
            {
                return &Instance;
            }

        public:

            TObject Instance;
        };

    } // namespace Internal

} // namespace Script

} // namespace Lumen

/**
 * Public
 */

template <Lumen::Script::CScriptObject TObject>
Lumen::Script::FValue Lumen::Script::MakeObjectValue ( TObject InInstance ) noexcept
{
    const TSharedPtr<Parser::IParserOpaque> Holder = MakeShared<Internal::TScriptObject<TObject>>( std::move( InInstance ) );
    return FValue::MakeOpaque( Holder );
}

/* */

template <Lumen::Script::CScriptObject TObject>
Lumen::Parser::FParserValue Lumen::Parser::TParserBinding<TObject>::Serialize ( const TObject &InValue )
{
    return Script::MakeObjectValue( InValue );
}

/* */

template <Lumen::Script::CScriptObject TObject>
Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<TObject>::Deserialize (
    const FParserValue &InNode, TObject &OutValue, const FStringView InPath, const FDeserializeOptions & /** InOptions */ )
{
    const Bool bOpaque = InNode.Kind == EValueKind::Opaque;
    if ( not bOpaque or InNode.Opaque->GetTypeToken() != FHash::TypeHash<TObject>() )
    {
        const FStringView Actual = bOpaque ? InNode.Opaque->GetTypeName() : Meta::EnumName( InNode.Kind );
        return MakeTypeMismatchFailure( std::format( "expected {} object, got {}", Script::TObjectTraits<TObject>::Name, Actual ),
                                        InNode.Location, FString( InPath ) );
    }
    OutValue = static_cast<Script::Internal::TScriptObject<TObject> *>( InNode.Opaque.Get() )->Instance;
    return {};
}
