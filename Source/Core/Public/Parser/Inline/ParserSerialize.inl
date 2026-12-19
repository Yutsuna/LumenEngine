/**
 * @file ParserSerialize.inl
 * @brief Serializes inline implementation.
 */

#pragma once

#include <Parser/ParserSerialize.hpp>

#include <Algo/ForEach.hpp>
#include <Algo/Range.hpp>

#include <Concepts/Boolean.hpp>
#include <Concepts/ConvertibleTo.hpp>
#include <Concepts/Numeric.hpp>
#include <Concepts/SameAs.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Variant.hpp>

#include <format>
#include <source_location>

/**
 * Internal
 */

template <typename TValue> Lumen::Parser::FParserValue Lumen::Parser::Internal::SerializeIntegral ( const TValue InValue )
{
    /**
     * INFO: Signed values are split into sign + magnitude so every width round-trips exactly
     */

    if constexpr ( Concepts::CIsSignedIntegral<TValue> )
    {
        const Bool bNegative   = InValue < 0;
        const UInt64 Magnitude = bNegative ? ( 0ULL - static_cast<UInt64>( InValue ) ) : static_cast<UInt64>( InValue );
        return FParserValue::MakeInteger( Magnitude, bNegative );
    }
    else
    {
        return FParserValue::MakeInteger( static_cast<UInt64>( InValue ), false );
    }
}

/**
 * Public
 */

template <typename TValue>
Lumen::Parser::FParserValue Lumen::Parser::Serialize /**< NOLINT(misc-no-recursion) */ ( const TValue &InValue )
{
    using Bare = std::remove_cvref_t<TValue>;

    /**
     * INFO: Booleans, floats and integers map to their dedicated node kinds
     */

    if constexpr ( Concepts::CSameAs<Bare, FParserValue> )
    {
        return InValue;
    }
    else if constexpr ( CParserBound<Bare> )
    {
        return TParserBinding<Bare>::Serialize( InValue );
    }
    else if constexpr ( Concepts::CIsBool<Bare> )
    {
        return FParserValue::MakeBool( InValue );
    }
    else if constexpr ( Concepts::CIsFloatingPoint<Bare> )
    {
        return FParserValue::MakeFloat( static_cast<Float64>( InValue ) );
    }
    else if constexpr ( Concepts::CIsIntegral<Bare> )
    {
        return Internal::SerializeIntegral( InValue );
    }

    /**
     * INFO: Enumerators serialize to their name; unnamed values fall back to the underlying integer
     */

    else if constexpr ( std::is_enum_v<Bare> )
    {
        const FStringView Name = Meta::EnumName( InValue );
        if ( Name == "<unknown>" )
        {
            return Internal::SerializeIntegral( static_cast<std::underlying_type_t<Bare>>( InValue ) );
        }
        return FParserValue::MakeString( FString( Name ) );
    }

    /**
     * INFO: String-like values become string nodes
     */

    else if constexpr ( Concepts::CConvertibleTo<const Bare &, FStringView> )
    {
        return FParserValue::MakeString( FString( static_cast<FStringView>( InValue ) ) );
    }

    /**
     * INFO: Source locations become "File:Line" strings
     */

    else if constexpr ( Concepts::CSameAs<Bare, std::source_location> )
    {
        return FParserValue::MakeString( std::format( "{}:{}", InValue.file_name(), InValue.line() ) );
    }

    /**
     * INFO: Monostate is the null node
     */

    else if constexpr ( Concepts::CSameAs<Bare, std::monostate> )
    {
        return FParserValue::MakeNull();
    }

    /**
     * INFO: Empty optionals serialize as null, engaged ones as their inner value
     */

    else if constexpr ( IsOptionalV<Bare> )
    {
        return InValue.HasValue() ? Serialize( *InValue ) : FParserValue::MakeNull();
    }

    /**
     * INFO: Variants serialize as a tagged { "Type", "Value" } object; monostate as null
     */

    else if constexpr ( IsVariantV<Bare> )
    {
        if ( std::holds_alternative<std::monostate>( InValue ) )
        {
            return FParserValue::MakeNull();
        }
        FParserValue Node = FParserValue::MakeObject();
        Node.Append( "Type", FParserValue::MakeString( FString( Meta::ActiveName( InValue ) ) ) );
        std::visit( [&Node] ( const auto &Alternative )
        {
            Node.Append( "Value", Serialize( Alternative ) );
        }, InValue );
        return Node;
    }

    /**
     * INFO: Ranges serialize as arrays
     */

    else if constexpr ( Concepts::CInputRange<const Bare> )
    {
        FParserValue Node = FParserValue::MakeArray();
        Algo::ForEach( InValue, [&Node] ( const auto &Element )
        {
            Node.Items.push_back( Serialize( Element ) );
        } );
        return Node;
    }

    /**
     * INFO: Reflected objects serialize as objects of their members
     */

    else if constexpr ( Meta::CReflected<Bare> )
    {
        FParserValue Node = FParserValue::MakeObject();
        Meta::ForEachMember( InValue, [&Node] ( const FStringView Name, const auto &Field )
        {
            Node.Append( FString( Name ), Serialize( Field ) );
        } );
        return Node;
    }
    else
    {
        static_assert( AlwaysFalseV<Bare>, "Serialize: unsupported field type" );
    }
}
