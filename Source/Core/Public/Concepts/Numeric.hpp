/**
 * @file Numeric.hpp
 * @brief Concept for all Numeric-related types.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>

#include <Concepts/Boolean.hpp>
#include <Concepts/RemoveCV.hpp>

namespace Lumen
{

namespace Internal
{

    /**
     * Integral
     */

    template <class TObjectType> inline constexpr Bool TIsIntegralImplV = false;

    template <> inline constexpr Bool TIsIntegralImplV<Bool>     = true;
    template <> inline constexpr Bool TIsIntegralImplV<AnsiChar> = true;
    template <> inline constexpr Bool TIsIntegralImplV<Int8>     = true;
    template <> inline constexpr Bool TIsIntegralImplV<UInt8>    = true;
    template <> inline constexpr Bool TIsIntegralImplV<WideChar> = true;
    template <> inline constexpr Bool TIsIntegralImplV<Int16>    = true;
    template <> inline constexpr Bool TIsIntegralImplV<UInt16>   = true;
    template <> inline constexpr Bool TIsIntegralImplV<Int32>    = true;
    template <> inline constexpr Bool TIsIntegralImplV<UInt32>   = true;
    template <> inline constexpr Bool TIsIntegralImplV<Int64>    = true;
    template <> inline constexpr Bool TIsIntegralImplV<UInt64>   = true;

#if not defined( LUMEN_PLATFORM_WINDOWS )
    /** On LLP64 (Windows), ISize/USize alias Int64/UInt64 — duplicate specializations. */
    template <> inline constexpr Bool TIsIntegralImplV<ISize> = true;
    template <> inline constexpr Bool TIsIntegralImplV<USize> = true;
#endif

    /**
     * Floating point
     */

    template <class TObjectType> inline constexpr Bool TIsFloatingPointImplV = false;

    template <> inline constexpr Bool TIsFloatingPointImplV<float>       = true;
    template <> inline constexpr Bool TIsFloatingPointImplV<double>      = true;
    template <> inline constexpr Bool TIsFloatingPointImplV<long double> = true;

    /**
     * Signed
     */

    template <class TObjectType, Bool = TIsIntegralImplV<TObjectType>> inline constexpr Bool TIsSignedImplV = false;

    template <class TObjectType> inline constexpr Bool TIsSignedImplV<TObjectType, true> = TObjectType( -1 ) < TObjectType( 0 );

    template <class TObjectType, Bool = TIsIntegralImplV<TObjectType>> inline constexpr Bool TIsUnsignedImplV = false;

    template <class TObjectType> inline constexpr Bool TIsUnsignedImplV<TObjectType, true> = not TIsSignedImplV<TObjectType>;

} // namespace Internal

namespace Concepts
{

    /**
     * Integral
     */

    template <class Type> inline constexpr Bool TIsIntegralT = Internal::TIsIntegralImplV<typename TRemoveCvV<Type>::Type>;

    /**
     * @concept CIsIntegral
     * @brief Concept for integral types.
     */
    template <class Type>
    concept CIsIntegral = TIsIntegralT<Type>;

    /**
     * Floating-point
     */

    template <class Type>
    inline constexpr Bool TIsFloatingPointT = Internal::TIsFloatingPointImplV<typename TRemoveCvV<Type>::Type>;

    /**
     * @concept CIsFloatingPoint
     * @brief Concept for floating-point types.
     */
    template <class Type>
    concept CIsFloatingPoint = TIsFloatingPointT<Type>;

    /**
     * Arithmetic
     */

    template <class Type> inline constexpr Bool TIsArithmeticT = TIsIntegralT<Type> or TIsFloatingPointT<Type>;

    /**
     * @concept CIsArithmetic
     * @brief Concept for arithmetic types (integral or floating-point).
     */
    template <class Type>
    concept CIsArithmetic = TIsArithmeticT<Type>;

    /**
     * Signed / unsigned integral
     */

    template <class Type> inline constexpr Bool TIsSignedIntegralT = Internal::TIsSignedImplV<typename TRemoveCvV<Type>::Type>;

    /**
     * @concept CIsSignedIntegral
     * @brief Concept for signed integral types (bool is not signed).
     */
    template <class Type>
    concept CIsSignedIntegral = TIsSignedIntegralT<Type>;

    template <class Type>
    inline constexpr Bool TIsUnsignedIntegralT = Internal::TIsUnsignedImplV<typename TRemoveCvV<Type>::Type>;

    /**
     * @concept CIsUnsignedIntegral
     * @brief Concept for unsigned integral types.
     */
    template <class Type>
    concept CIsUnsignedIntegral = TIsUnsignedIntegralT<Type>;

    /**
     * Number
     */

    template <class Type> inline constexpr Bool TIsNumberT = TIsArithmeticT<Type> and not Internal::TIsBoolV<Type>;

    /**
     * @concept CIsNumber
     * @brief Concept for usable numbers: arithmetic types excluding Bool.
     */
    template <class Type>
    concept CIsNumber = TIsNumberT<Type>;

} // namespace Concepts

} // namespace Lumen
