/**
 * @file RHICheckedMath.inl
 * @brief Inline overflow-checked arithmetic.
 */

#pragma once

#include <RHI/Utilities/RHICheckedMath.hpp>

/**
 * Public
 */

template <typename ValueType>
    requires Lumen::Concepts::CIsUnsignedIntegral<ValueType>
constexpr Lumen::TOptional<ValueType> Lumen::RHI::RHICheckedAdd ( const ValueType InLeft, const ValueType InRight ) noexcept
{
    if ( InRight > std::numeric_limits<ValueType>::max() - InLeft )
    {
        return {};
    }
    return TOptional<ValueType>( static_cast<ValueType>( InLeft + InRight ) );
}

template <typename ValueType>
    requires Lumen::Concepts::CIsUnsignedIntegral<ValueType>
constexpr Lumen::TOptional<ValueType> Lumen::RHI::RHICheckedMultiply ( const ValueType InLeft, const ValueType InRight ) noexcept
{
    if ( InLeft != 0U and InRight > std::numeric_limits<ValueType>::max() / InLeft )
    {
        return {};
    }
    return TOptional<ValueType>( static_cast<ValueType>( InLeft * InRight ) );
}

template <typename ValueType>
    requires Lumen::Concepts::CIsUnsignedIntegral<ValueType>
constexpr Lumen::TOptional<ValueType> Lumen::RHI::RHICheckedDivideCeil ( const ValueType InDividend,
                                                                         const ValueType InDivisor ) noexcept
{
    if ( InDivisor == 0U )
    {
        return {};
    }
    const ValueType Quotient  = static_cast<ValueType>( InDividend / InDivisor );
    const ValueType Remainder = static_cast<ValueType>( InDividend % InDivisor );
    return RHICheckedAdd( Quotient, static_cast<ValueType>( Remainder != 0U ? 1U : 0U ) );
}

template <typename DestinationType, typename SourceType>
    requires Lumen::Concepts::CIsIntegral<DestinationType> and Lumen::Concepts::CIsIntegral<SourceType>
constexpr Lumen::TOptional<DestinationType> Lumen::RHI::RHICheckedCast ( const SourceType InValue ) noexcept
{
    if constexpr ( Concepts::CIsSignedIntegral<SourceType> == Concepts::CIsSignedIntegral<DestinationType> )
    {
        using CommonType = std::common_type_t<SourceType, DestinationType>;
        if ( static_cast<CommonType>( InValue ) < static_cast<CommonType>( std::numeric_limits<DestinationType>::min() ) or
             static_cast<CommonType>( InValue ) > static_cast<CommonType>( std::numeric_limits<DestinationType>::max() ) )
        {
            return {};
        }
    }
    else if constexpr ( Concepts::CIsSignedIntegral<SourceType> )
    {
        if ( InValue < 0 )
        {
            return {};
        }
        using UnsignedSource = std::make_unsigned_t<SourceType>;
        if ( static_cast<UnsignedSource>( InValue ) > std::numeric_limits<DestinationType>::max() )
        {
            return {};
        }
    }
    else
    {
        using UnsignedDestination = std::make_unsigned_t<DestinationType>;
        if ( InValue > static_cast<UnsignedDestination>( std::numeric_limits<DestinationType>::max() ) )
        {
            return {};
        }
    }
    return TOptional<DestinationType>( static_cast<DestinationType>( InValue ) );
}
