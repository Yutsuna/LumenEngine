/**
 * @file ParserBinding.inl
 * @brief IsParsable and the maths bindings.
 */

#pragma once

#include <Parser/ParserBinding.hpp>

#include <format>

/**
 * Internal
 */

template <typename TValue, typename... TAncestors> consteval Lumen::Bool Lumen::Parser::Internal::IsParsable () noexcept
{
    using Bare = std::remove_cvref_t<TValue>;

    if constexpr ( ( Concepts::CSameAs<Bare, TAncestors> or ... ) )
    {
        return true;
    }
    else if constexpr ( Concepts::CSameAs<Bare, FParserValue> )
    {
        return true;
    }
    else if constexpr ( CParserBound<Bare> )
    {
        if constexpr ( requires { typename TParserBinding<Bare>::FElement; } )
        {
            return IsParsable<typename TParserBinding<Bare>::FElement, TAncestors..., Bare>();
        }
        else
        {
            return true;
        }
    }
    else if constexpr ( Concepts::CIsArithmetic<Bare> or std::is_enum_v<Bare> or Concepts::CSameAs<Bare, std::monostate> )
    {
        return true;
    }
    else if constexpr ( Concepts::CConvertibleTo<const Bare &, FStringView> )
    {
        return std::is_assignable_v<Bare &, const FString &> and not Concepts::CSameAs<Bare, FStringView>;
    }
    else if constexpr ( IsOptionalV<Bare> )
    {
        return IsParsable<std::remove_cvref_t<decltype( *std::declval<Bare &>() )>, TAncestors..., Bare>();
    }
    else if constexpr ( IsVariantV<Bare> )
    {
        return []<typename... TAlternatives>( const std::variant<TAlternatives...> * ) consteval
        {
            return ( IsParsable<TAlternatives, TAncestors..., Bare>() and ... );
        }( static_cast<const Bare *>( nullptr ) );
    }
    else if constexpr ( requires( Bare &Range ) {
                            typename Bare::value_type;
                            Range.push_back( std::declval<typename Bare::value_type>() );
                        } )
    {
        return IsParsable<typename Bare::value_type, TAncestors..., Bare>();
    }
    else if constexpr ( Meta::CReflected<Bare> )
    {
        return Meta::AllMemberTypes<Bare>( []<typename TMember>() consteval
        {
            return IsParsable<TMember, TAncestors..., Bare>();
        } );
    }
    else
    {
        return false;
    }
}

/**
 * Public
 */

template <typename TComponent, Lumen::USize Dimension>
Lumen::Parser::FParserValue Lumen::Parser::TParserBinding<Lumen::Maths::TVec<TComponent, Dimension>>::Serialize (
    const Maths::TVec<TComponent, Dimension> &InValue )
{
    FParserValue Node = FParserValue::MakeArray();
    for ( USize Index = 0U; Index < Dimension; ++Index )
    {
        Node.Items.push_back( Lumen::Parser::Serialize( InValue[Index] ) );
    }
    return Node;
}

/* */

template <typename TComponent, Lumen::USize Dimension>
Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<Lumen::Maths::TVec<TComponent, Dimension>>::Deserialize (
    const FParserValue &InNode,
    Maths::TVec<TComponent, Dimension> &OutValue,
    const FStringView InPath,
    const FDeserializeOptions &InOptions )
{
    if ( InNode.Kind != EValueKind::Array or InNode.Items.size() != Dimension )
    {
        return MakeTypeMismatchFailure( std::format( "expected an array of {} numbers", Dimension ), InNode.Location,
                                        FString( InPath ) );
    }
    for ( USize Index = 0U; Index < Dimension; ++Index )
    {
        LUMEN_TRY( Internal::DeserializeValue( InNode.Items[Index], OutValue[Index], std::format( "{}[{}]", InPath, Index ),
                                               InOptions ) );
    }
    return {};
}

/* */

template <typename TComponent, Lumen::USize Rows, Lumen::USize Columns>
Lumen::Parser::FParserValue Lumen::Parser::TParserBinding<Lumen::Maths::TMatrix<TComponent, Rows, Columns>>::Serialize (
    const Maths::TMatrix<TComponent, Rows, Columns> &InValue )
{
    FParserValue Node = FParserValue::MakeArray();
    for ( USize Column = 0U; Column < Columns; ++Column )
    {
        Node.Items.push_back( Lumen::Parser::Serialize( InValue[Column] ) );
    }
    return Node;
}

/* */

template <typename TComponent, Lumen::USize Rows, Lumen::USize Columns>
Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<Lumen::Maths::TMatrix<TComponent, Rows, Columns>>::Deserialize (
    const FParserValue &InNode,
    Maths::TMatrix<TComponent, Rows, Columns> &OutValue,
    const FStringView InPath,
    const FDeserializeOptions &InOptions )
{
    if ( InNode.Kind != EValueKind::Array or InNode.Items.size() != Columns )
    {
        return MakeTypeMismatchFailure( std::format( "expected an array of {} columns", Columns ), InNode.Location,
                                        FString( InPath ) );
    }
    for ( USize Column = 0U; Column < Columns; ++Column )
    {
        LUMEN_TRY( Internal::DeserializeValue( InNode.Items[Column], OutValue[Column], std::format( "{}[{}]", InPath, Column ),
                                               InOptions ) );
    }
    return {};
}

/* */

inline Lumen::Parser::FParserValue
Lumen::Parser::TParserBinding<Lumen::HAL::FDuration>::Serialize ( const HAL::FDuration &InValue )
{
    return FParserValue::MakeFloat( InValue.ToSeconds() );
}

/* */

inline Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<Lumen::HAL::FDuration>::Deserialize (
    const FParserValue &InNode, HAL::FDuration &OutValue, const FStringView InPath, const FDeserializeOptions &InOptions )
{
    Float64 Seconds = 0.0;
    LUMEN_TRY( Internal::DeserializeValue( InNode, Seconds, InPath, InOptions ) );
    OutValue = HAL::FDuration::FromSeconds( Seconds );
    return {};
}

/* */

template <Lumen::Parser::CStrongId TId>
Lumen::Parser::FParserValue Lumen::Parser::TParserBinding<TId>::Serialize ( const TId &InValue )
{
    return FParserValue::MakeInteger( InValue.GetValue(), false );
}

/* */

template <Lumen::Parser::CStrongId TId>
Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<TId>::Deserialize ( const FParserValue &InNode,
                                                                                    TId &OutValue,
                                                                                    const FStringView InPath,
                                                                                    const FDeserializeOptions &InOptions )
{
    UInt64 Value = 0ULL;
    LUMEN_TRY( Internal::DeserializeValue( InNode, Value, InPath, InOptions ) );
    OutValue = TId( Value );
    return {};
}
