/**
 * @file ParserDeserialize.inl
 * @brief Deserializes inline implementation.
 */

#pragma once

#include <Meta/Reflection.hpp>
#include <Parser/ParserDeserialize.hpp>

#include <Algo/Range.hpp>

#include <Concepts/Boolean.hpp>
#include <Concepts/Numeric.hpp>
#include <Concepts/SameAs.hpp>

#include <String/StringUtils.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Variant.hpp>

#include <format>

/**
 * Public
 */

template <typename TTarget>
Lumen::Parser::TParseResult<void>
Lumen::Parser::Deserialize ( const FParserValue &InNode, TTarget &OutTarget, const FDeserializeOptions &InOptions )
{
    return Internal::DeserializeValue( InNode, OutTarget, {}, InOptions );
}

/**
 * Internal
 */

inline Lumen::FString Lumen::Parser::Internal::JoinPath ( const FStringView InParent, const FStringView InName )
{
    return InParent.empty() ? FString( InName ) : std::format( "{}.{}", InParent, InName );
}

/* */

inline Lumen::Bool
Lumen::Parser::Internal::NameEquals ( const FStringView InNameA, const FStringView InNameB, const Bool bInNoCaseSensitive )
{
    return bInNoCaseSensitive ? EqualsIgnoreCase( InNameA, InNameB ) : ( InNameA == InNameB );
}

/* */

inline Lumen::TUnexpected<Lumen::Parser::FParserError>
Lumen::Parser::Internal::Mismatch ( const FParserValue &InNode, const FStringView InExpected, const FStringView InPath )
{
    return MakeTypeMismatchFailure( std::format( "expected {}, got {}", InExpected, Meta::EnumName( InNode.Kind ) ),
                                    InNode.Location, FString( InPath ) );
}

/* */

template <typename TValue>
Lumen::Bool Lumen::Parser::Internal::TryAssignInteger ( const UInt64 InMagnitude, const Bool bInNegative, TValue &OutValue )
{
    /**
     * INFO: Signed targets accept up to 2^digits in magnitude, and only when negative
     */

    if constexpr ( Concepts::CIsSignedIntegral<TValue> )
    {
        constexpr UInt64 Limit = static_cast<UInt64>( 1 ) << std::numeric_limits<TValue>::digits;
        if ( InMagnitude > Limit or ( InMagnitude == Limit and not bInNegative ) )
        {
            return false;
        }
        OutValue =
            bInNegative ? static_cast<TValue>( static_cast<UInt64>( 0 ) - InMagnitude ) : static_cast<TValue>( InMagnitude );
        return true;
    }

    /**
     * INFO: Unsigned targets reject negative values and overflow
     */

    else
    {
        if ( ( bInNegative and InMagnitude != 0 ) or InMagnitude > std::numeric_limits<TValue>::max() )
        {
            return false;
        }
        OutValue = static_cast<TValue>( InMagnitude );
        return true;
    }
}

/* */

template <typename TValue> Lumen::TOptional<TValue> Lumen::Parser::Internal::ScalarFromString ( const FStringView InText )
{
    TValue Value{};
    if ( not TryParseNumber( InText, Value ) )
    {
        return {};
    }
    return TOptional<TValue>( std::move( Value ) );
}

/* */

inline Lumen::TOptional<Lumen::Bool> Lumen::Parser::Internal::BoolFromString ( const FStringView InText )
{
    if ( EqualsIgnoreCase( InText, "true" ) or InText == "1" )
    {
        return TOptional<Bool>( true );
    }
    if ( EqualsIgnoreCase( InText, "false" ) or InText == "0" )
    {
        return TOptional<Bool>( false );
    }
    return {};
}

/* */

template <typename TEnum>
    requires std::is_enum_v<TEnum>
Lumen::TOptional<TEnum> Lumen::Parser::Internal::EnumeratorFromString ( const FStringView InName, const Bool bInNoCaseSensitive )
{
    TOptional<TEnum> Match;
    Meta::ForEachEnumerator<TEnum>( [&] ( const FStringView Name, const TEnum Value )
    {
        if ( Match.HasValue() )
        {
            return;
        }
        const Bool bHit = NameEquals( Name, InName, bInNoCaseSensitive );
        if ( bHit )
        {
            Match.Emplace( Value );
        }
    } );
    return Match;
}

/* */

template <typename TEnum>
    requires std::is_enum_v<TEnum>
Lumen::Parser::TParseResult<void> Lumen::Parser::Internal::DeserializeEnum ( const FParserValue &InNode,
                                                                             TEnum &OutValue,
                                                                             const FStringView InPath,
                                                                             const FDeserializeOptions &InOptions )
{
    using FUnderlying = std::underlying_type_t<TEnum>;

    /**
     * INFO: A string is one enumerator name, or several combined with '|' (flags);
     *       a "::"-qualified part keeps only the enumerator name
     */

    if ( InNode.Kind == EValueKind::String or InNode.Kind == EValueKind::Text )
    {
        const FStringView Text  = InNode.Text;
        FUnderlying Accumulated = 0;
        USize Start             = 0;
        while ( Start <= Text.size() )
        {
            const USize Bar       = Text.find( '|', Start );
            FStringView Part      = TrimBlanks( Text.substr( Start, Bar == FString::npos ? FString::npos : Bar - Start ) );
            const USize Qualifier = Part.rfind( "::" );
            if ( Qualifier != FStringView::npos )
            {
                Part.remove_prefix( Qualifier + 2 );
            }

            /**
             * INFO: An unknown name falls back to a numeric coercion when enabled, on the last part only
             */

            const TOptional<TEnum> Match = EnumeratorFromString<TEnum>( Part, InOptions.bNoCaseSensitive );
            if ( not Match.HasValue() )
            {
                if ( InOptions.bCoerceStrings and Bar == FString::npos )
                {
                    if ( const TOptional<FUnderlying> Number = ScalarFromString<FUnderlying>( Part ) )
                    {
                        OutValue = static_cast<TEnum>( *Number );
                        return {};
                    }
                }
                return MakeInvalidEnumeratorFailure(
                    std::format( "unknown enumerator '{}' for {}", Part, Meta::TypeName<TEnum>() ), InNode.Location,
                    FString( InPath ) );
            }
            Accumulated |= static_cast<FUnderlying>( *Match );
            if ( Bar == FString::npos )
            {
                break;
            }
            Start = Bar + 1;
        }
        OutValue = static_cast<TEnum>( Accumulated );
        return {};
    }

    /**
     * INFO: An integer node assigns through the underlying type, with range checking
     */

    if ( InNode.Kind == EValueKind::Integer )
    {
        FUnderlying Underlying{};
        if ( not TryAssignInteger( InNode.Magnitude, InNode.bNegative, Underlying ) )
        {
            return MakeOutOfRangeFailure( std::format( "value out of range for {}", Meta::TypeName<TEnum>() ), InNode.Location,
                                          FString( InPath ) );
        }
        OutValue = static_cast<TEnum>( Underlying );
        return {};
    }

    return Mismatch( InNode, "enumerator name or integer", InPath );
}

/* */

template <typename... TAlternatives>
Lumen::Parser::TParseResult<void> Lumen::Parser::Internal::DeserializeVariantAlternative /**< NOLINT(misc-no-recursion) */ (
    const FParserValue &InValueNode,
    std::variant<TAlternatives...> &OutValue,
    const FStringView InTypeName,
    const FStringView InPath,
    const FDeserializeOptions &InOptions )
{
    /**
     * INFO: The "None" tag maps to a monostate alternative when one exists
     */

    const Bool bNone = NameEquals( InTypeName, "None", InOptions.bNoCaseSensitive );
    if ( bNone )
    {
        if constexpr ( ( Concepts::CSameAs<TAlternatives, std::monostate> or ... ) )
        {
            OutValue = std::monostate{};
            return {};
        }
    }

    /**
     * INFO: Try each alternative whose type name matches the tag
     */

    TParseResult<void> Result = MakeTypeMismatchFailure( std::format( "unknown variant alternative '{}'", InTypeName ),
                                                         InValueNode.Location, FString( InPath ) );

    (
        [&]<typename TAlternative>
    {
        if ( Result.HasValue() )
        {
            return;
        }
        const FStringView Name = Meta::TypeName<TAlternative>();
        const Bool bHit        = NameEquals( Name, InTypeName, InOptions.bNoCaseSensitive );
        if ( not bHit )
        {
            return;
        }
        TAlternative Alternative{};
        Result = DeserializeValue( InValueNode, Alternative, JoinPath( InPath, "Value" ), InOptions );
        if ( Result.HasValue() )
        {
            OutValue = std::move( Alternative );
        }
    }.template operator()<TAlternatives>(),
        ... );

    return Result;
}

/* */

template <typename TValue>
Lumen::Parser::TParseResult<void> Lumen::Parser::Internal::DeserializeValue /**< NOLINT(misc-no-recursion) */
    ( const FParserValue &InNode, TValue &OutValue, const FStringView InPath, const FDeserializeOptions &InOptions )
{
    using Bare = std::remove_cvref_t<TValue>;

    /**
     * INFO: Booleans accept a native bool node, or a coerced string when enabled
     */

    if constexpr ( Concepts::CSameAs<Bare, FParserValue> )
    {
        OutValue = InNode;
        return {};
    }
    else if constexpr ( CParserBound<Bare> )
    {
        return TParserBinding<Bare>::Deserialize( InNode, OutValue, InPath, InOptions );
    }
    else if constexpr ( Concepts::CIsBool<Bare> )
    {
        if ( InNode.Kind == EValueKind::Bool )
        {
            OutValue = InNode.bBoolean;
            return {};
        }
        if ( InOptions.bCoerceStrings and InNode.Kind == EValueKind::String )
        {
            if ( const TOptional<Bool> Coerced = BoolFromString( InNode.Text ) )
            {
                OutValue = *Coerced;
                return {};
            }
        }
        return Mismatch( InNode, "bool", InPath );
    }

    /**
     * INFO: Floating-point targets accept float and integer nodes, or a coerced string
     */

    else if constexpr ( Concepts::CIsFloatingPoint<Bare> )
    {
        if ( InNode.Kind == EValueKind::Float )
        {
            OutValue = static_cast<Bare>( InNode.Real );
            return {};
        }
        if ( InNode.Kind == EValueKind::Integer )
        {
            const Float64 Signed =
                InNode.bNegative ? -static_cast<Float64>( InNode.Magnitude ) : static_cast<Float64>( InNode.Magnitude );
            OutValue = static_cast<Bare>( Signed );
            return {};
        }
        if ( InOptions.bCoerceStrings and InNode.Kind == EValueKind::String )
        {
            if ( const TOptional<Bare> Coerced = ScalarFromString<Bare>( InNode.Text ) )
            {
                OutValue = *Coerced;
                return {};
            }
        }
        return Mismatch( InNode, "number", InPath );
    }

    /**
     * INFO: Integral targets accept integer nodes with range checking, or a coerced string
     */

    else if constexpr ( Concepts::CIsIntegral<Bare> )
    {
        if ( InNode.Kind == EValueKind::Integer )
        {
            if ( not TryAssignInteger( InNode.Magnitude, InNode.bNegative, OutValue ) )
            {
                return MakeOutOfRangeFailure( std::format( "value out of range for {}", Meta::TypeName<Bare>() ), InNode.Location,
                                              FString( InPath ) );
            }
            return {};
        }
        if ( InOptions.bCoerceStrings and InNode.Kind == EValueKind::String )
        {
            if ( const TOptional<Bare> Coerced = ScalarFromString<Bare>( InNode.Text ) )
            {
                OutValue = *Coerced;
                return {};
            }
        }
        return Mismatch( InNode, "integer", InPath );
    }

    /**
     * INFO: Enums go through the enumerator-name binder
     */

    else if constexpr ( std::is_enum_v<Bare> )
    {
        return DeserializeEnum( InNode, OutValue, InPath, InOptions );
    }

    /**
     * INFO: String-like targets copy the text of string nodes
     */

    else if constexpr ( Concepts::CConvertibleTo<const Bare &, FStringView> )
    {
        static_assert( not Concepts::CSameAs<Bare, FStringView>,
                       "Deserialize: FStringView fields cannot be bound (would dangle into the DOM)." );
        if ( InNode.Kind == EValueKind::String or InNode.Kind == EValueKind::Text )
        {
            OutValue = InNode.Text;
            return {};
        }
        return Mismatch( InNode, "string", InPath );
    }

    /**
     * INFO: Monostate accepts only the null node
     */

    else if constexpr ( Concepts::CSameAs<Bare, std::monostate> )
    {
        if ( InNode.Kind == EValueKind::Null )
        {
            return {};
        }
        return Mismatch( InNode, "null", InPath );
    }

    /**
     * INFO: A null node resets an optional; anything else binds the inner value
     */

    else if constexpr ( IsOptionalV<Bare> )
    {
        if ( InNode.Kind == EValueKind::Null )
        {
            OutValue.Reset();
            return {};
        }
        std::remove_cvref_t<decltype( *OutValue )> Inner{};
        LUMEN_TRY( DeserializeValue( InNode, Inner, InPath, InOptions ) );
        OutValue.Emplace( std::move( Inner ) );
        return {};
    }

    /**
     * INFO: Variants bind from a tagged { "Type", "Value" } object; null resets a monostate alternative
     */

    else if constexpr ( IsVariantV<Bare> )
    {
        if ( InNode.Kind == EValueKind::Null )
        {
            if constexpr ( requires { OutValue = std::monostate{}; } )
            {
                OutValue = std::monostate{};
                return {};
            }
        }
        const FParserValue *TypeNode  = InNode.Find( "Type" );
        const FParserValue *ValueNode = InNode.Find( "Value" );
        if ( InNode.Kind != EValueKind::Object or TypeNode == nullptr or ValueNode == nullptr )
        {
            return Mismatch( InNode, R"(tagged object { "Type", "Value" })", InPath );
        }
        if ( TypeNode->Kind != EValueKind::String and TypeNode->Kind != EValueKind::Text )
        {
            return Mismatch( *TypeNode, "string variant tag", JoinPath( InPath, "Type" ) );
        }
        return DeserializeVariantAlternative( *ValueNode, OutValue, TypeNode->Text, InPath, InOptions );
    }

    /**
     * INFO: Growable ranges bind from array nodes, element by element
     */

    else if constexpr ( Concepts::CInputRange<Bare> and
                        requires( Bare &Range, Algo::Internal::TRangeElementValue<Bare> Element ) {
                            Range.push_back( std::move( Element ) );
                        } )
    {
        if ( InNode.Kind != EValueKind::Array )
        {
            return Mismatch( InNode, "array", InPath );
        }
        Bare Bound{};
        if constexpr ( requires { Bound.reserve( USize{} ); } )
        {
            Bound.reserve( InNode.Items.size() );
        }
        USize Index = 0;
        for ( const FParserValue &Child : InNode.Items )
        {
            const FString ElementPath = std::format( "{}[{}]", InPath, Index );
            Algo::Internal::TRangeElementValue<Bare> Element{};
            LUMEN_TRY( DeserializeValue( Child, Element, ElementPath, InOptions ) );
            Bound.push_back( std::move( Element ) );
            ++Index;
        }
        OutValue = std::move( Bound );
        return {};
    }

    /**
     * INFO: Reflected objects bind each object member to the field of the same name
     */

    else if constexpr ( Meta::CReflected<Bare> )
    {
#if LUMEN_HAS_REFLECTION
        if ( InNode.Kind != EValueKind::Object )
        {
            return Mismatch( InNode, "object", InPath );
        }
        for ( USize Index = 0; Index < InNode.Keys.size(); ++Index )
        {
            const FString &Key        = InNode.Keys[Index];
            const FParserValue &Child = InNode.Items[Index];
            Bool bFound               = false;
            TParseResult<void> FieldResult{};
            Meta::ForEachMember( OutValue, [&] ( const FStringView Name, auto &Field )
            {
                if ( bFound )
                {
                    return;
                }
                const Bool bHit = NameEquals( Name, Key, InOptions.bNoCaseSensitive );
                if ( not bHit )
                {
                    return;
                }
                bFound      = true;
                FieldResult = DeserializeValue( Child, Field, JoinPath( InPath, Name ), InOptions );
            } );
            if ( not bFound )
            {
                if ( InOptions.bAllowUnknownKeys )
                {
                    continue;
                }
                return MakeUnknownKeyFailure( std::format( "unknown key '{}'", JoinPath( InPath, Key ) ), Child.Location,
                                              FString( InPath ) );
            }
            if ( not FieldResult )
            {
                return ForwardFailure( FieldResult );
            }
        }
        return {};
#else
        return MakeTypeMismatchFailure( "static reflection is unavailable in this build", InNode.Location, FString( InPath ) );
#endif
    }
    else
    {
        static_assert( AlwaysFalseV<Bare>, "Deserialize: unsupported field type" );
    }
}
