/**
 * @file ScriptValue.cpp
 * @brief Implementation of the script value model.
 */

#include <Script/ScriptValue.hpp>

#include <Parser/ParserJSON.hpp>

/**
 * Public
 */

Lumen::UInt64 Lumen::Script::ICallable::GetTypeToken () const noexcept
{
    return FHash::TypeHash<ICallable>();
}

/* */

Lumen::FStringView Lumen::Script::ICallable::GetTypeName () const noexcept
{
    return "Function";
}

/* */

Lumen::Script::FScriptObject::FScriptObject ( const FObjectType &InType ) noexcept : Type( InType )
{
    /* */
}

/* */

const Lumen::Script::FObjectType &Lumen::Script::FScriptObject::GetType () const noexcept
{
    return Type;
}

/* */

Lumen::UInt64 Lumen::Script::FScriptObject::GetTypeToken () const noexcept
{
    return Type.TypeToken;
}

/* */

Lumen::FStringView Lumen::Script::FScriptObject::GetTypeName () const noexcept
{
    return Type.Name;
}

/* */

Lumen::TSharedPtr<Lumen::Script::FScriptObject> Lumen::Script::FindObject ( const FValue &InValue ) noexcept
{
    if ( InValue.Kind != Parser::EValueKind::Opaque or InValue.Opaque->GetTypeToken() == FHash::TypeHash<ICallable>() )
    {
        return {};
    }
    return StaticCastSharedPtr<FScriptObject>( InValue.Opaque );
}

/* */

Lumen::TSharedPtr<Lumen::Script::ICallable> Lumen::Script::FindCallable ( const FValue &InValue ) noexcept
{
    if ( InValue.Kind != Parser::EValueKind::Opaque or InValue.Opaque->GetTypeToken() != FHash::TypeHash<ICallable>() )
    {
        return {};
    }
    return StaticCastSharedPtr<ICallable>( InValue.Opaque );
}

/* */

Lumen::Script::FValue Lumen::Script::ParseLiteral ( const FStringView InText ) noexcept
{
    return Parser::ReadJSON( InText ).ValueOrElse( [InText] () noexcept
    {
        return FValue::MakeString( FString( InText ) );
    } );
}
