/**
 * @file ParserPatch.inl
 * @brief TPatch and its binding.
 */

#pragma once

#include <Parser/ParserPatch.hpp>

/**
 * Public
 */

template <Lumen::Parser::CParsable TValue>
Lumen::Parser::TPatch<TValue> Lumen::Parser::TPatch<TValue>::From ( const TValue &InValue ) noexcept
{
    TPatch Patch;
    Patch.Fields = Lumen::Parser::Serialize( InValue );
    return Patch;
}

/* */

template <Lumen::Parser::CParsable TValue>
Lumen::Parser::TParseResult<TValue> Lumen::Parser::TPatch<TValue>::ApplyTo ( TValue InCurrent ) const noexcept
{
    /**
     * INFO: Whether unknown names and text values are accepted was settled when the patch was read.
     */
    LUMEN_TRY( Lumen::Parser::Deserialize( Fields, InCurrent, { .bAllowUnknownKeys = true, .bCoerceStrings = true } ) );
    return InCurrent;
}

/* */

template <Lumen::Parser::CParsable TValue>
Lumen::Parser::FParserValue
Lumen::Parser::TParserBinding<Lumen::Parser::TPatch<TValue>>::Serialize ( const TPatch<TValue> &InValue )
{
    return InValue.Fields;
}

/* */

template <Lumen::Parser::CParsable TValue>
Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<Lumen::Parser::TPatch<TValue>>::Deserialize (
    const FParserValue &InNode, TPatch<TValue> &OutValue, const FStringView InPath, const FDeserializeOptions &InOptions )
{
    if ( InNode.Kind == EValueKind::Null )
    {
        OutValue = {};
        return {};
    }

    TValue Checked{};
    LUMEN_TRY( Internal::DeserializeValue( InNode, Checked, InPath, InOptions ) );
    OutValue.Fields = InNode;
    return {};
}
