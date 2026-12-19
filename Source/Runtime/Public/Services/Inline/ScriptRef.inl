/**
 * @file ScriptRef.inl
 * @brief Weak reference binding.
 */

#pragma once

#include <Services/ScriptRef.hpp>

/**
 * Public
 */

template <Lumen::Runtime::CScriptRef TRef>
Lumen::Parser::FParserValue Lumen::Parser::TParserBinding<TRef>::Serialize ( const TRef &InValue )
{
    return Lumen::Parser::Serialize( InValue.Id );
}

/* */

template <Lumen::Runtime::CScriptRef TRef>
Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<TRef>::Deserialize ( const FParserValue &InNode,
                                                                                     TRef &OutValue,
                                                                                     const FStringView InPath,
                                                                                     const FDeserializeOptions &InOptions )
{
    if ( InNode.Kind == EValueKind::Opaque )
    {
        typename Runtime::TScriptRefTraits<TRef>::FHandle Handle;
        LUMEN_TRY( Internal::DeserializeValue( InNode, Handle, InPath, InOptions ) );
        OutValue = TRef( Handle );
        return {};
    }
    return Internal::DeserializeValue( InNode, OutValue.Id, InPath, InOptions );
}
