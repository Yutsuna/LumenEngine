/**
 * @file ParserValue.cpp
 * @brief Implementation of Parser Value.
 */

#include <Parser/ParserValue.hpp>

#include <Algo/Find.hpp>

#include <format>

/**
 * Static
 */

Lumen::Parser::FParserValue Lumen::Parser::FParserValue::MakeNull ( const FParserLocation InLocation ) noexcept
{
    Lumen::Parser::FParserValue Value;
    Value.Location = InLocation;
    return Value;
}

/* */

Lumen::Parser::FParserValue Lumen::Parser::FParserValue::MakeBool ( const Bool bInValue,
                                                                    const FParserLocation InLocation ) noexcept
{
    Lumen::Parser::FParserValue Value;
    Value.Kind     = EValueKind::Bool;
    Value.bBoolean = bInValue;
    Value.Location = InLocation;
    return Value;
}

/* */

Lumen::Parser::FParserValue Lumen::Parser::FParserValue::MakeInteger ( const UInt64 InMagnitude,
                                                                       const Bool bInNegative,
                                                                       const FParserLocation InLocation ) noexcept
{
    Lumen::Parser::FParserValue Value;
    Value.Kind      = EValueKind::Integer;
    Value.Magnitude = InMagnitude;
    Value.bNegative = bInNegative;
    Value.Location  = InLocation;
    return Value;
}

/* */

Lumen::Parser::FParserValue Lumen::Parser::FParserValue::MakeFloat ( const Float64 InValue,
                                                                     const FParserLocation InLocation ) noexcept
{
    Lumen::Parser::FParserValue Value;
    Value.Kind     = EValueKind::Float;
    Value.Real     = InValue;
    Value.Location = InLocation;
    return Value;
}

/* */

Lumen::Parser::FParserValue Lumen::Parser::FParserValue::MakeString ( FString InText, const FParserLocation InLocation ) noexcept
{
    Lumen::Parser::FParserValue Value;
    Value.Kind     = EValueKind::String;
    Value.Text     = std::move( InText );
    Value.Location = InLocation;
    return Value;
}

/* */

Lumen::Parser::FParserValue Lumen::Parser::FParserValue::MakeText ( FString InText, const FParserLocation InLocation ) noexcept
{
    Lumen::Parser::FParserValue Value;
    Value.Kind     = EValueKind::Text;
    Value.Text     = std::move( InText );
    Value.Location = InLocation;
    return Value;
}

/* */

Lumen::Parser::FParserValue Lumen::Parser::FParserValue::MakeArray ( const FParserLocation InLocation ) noexcept
{
    Lumen::Parser::FParserValue Value;
    Value.Kind     = EValueKind::Array;
    Value.Location = InLocation;
    return Value;
}

/* */

Lumen::Parser::FParserValue Lumen::Parser::FParserValue::MakeObject ( const FParserLocation InLocation ) noexcept
{
    Lumen::Parser::FParserValue Value;
    Value.Kind     = EValueKind::Object;
    Value.Location = InLocation;
    return Value;
}

/* */

Lumen::Parser::FParserValue Lumen::Parser::FParserValue::MakeOpaque ( TSharedPtr<IParserOpaque> InOpaque ) noexcept
{
    Lumen::Parser::FParserValue Value;
    if ( not InOpaque )
    {
        return Value;
    }
    Value.Kind   = EValueKind::Opaque;
    Value.Text   = std::format( "<{}>", InOpaque->GetTypeName() );
    Value.Opaque = std::move( InOpaque );
    return Value;
}

/**
 * Public
 */

Lumen::USize Lumen::Parser::FParserValue::IndexOf ( const FStringView InKey ) const noexcept
{
    const FString *Found = Algo::Find( Keys, InKey );
    return Found != nullptr ? static_cast<USize>( Found - Keys.data() ) : NoIndex;
}

/* */

Lumen::Bool Lumen::Parser::FParserValue::HasKey ( const FStringView InKey ) const noexcept
{
    return IndexOf( InKey ) != NoIndex;
}

/* */

const Lumen::Parser::FParserValue *Lumen::Parser::FParserValue::Find ( const FStringView InKey ) const noexcept
{
    const USize Index = IndexOf( InKey );
    return Index == NoIndex ? nullptr : &Items.at( Index );
}

/* */

Lumen::Parser::FParserValue *Lumen::Parser::FParserValue::Find ( const FStringView InKey ) noexcept
{
    const USize Index = IndexOf( InKey );
    return Index == NoIndex ? nullptr : &Items.at( Index );
}

/* */

void Lumen::Parser::FParserValue::Append ( FString InKey, FParserValue InValue )
{
    Keys.push_back( std::move( InKey ) );
    Items.push_back( std::move( InValue ) );
}
