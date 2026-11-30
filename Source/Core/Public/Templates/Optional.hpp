/**
 * @file Optional.hpp
 * @brief TOptional type declaration
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>

#include <Concepts/ConstructibleFrom.hpp>
#include <Concepts/ConvertibleTo.hpp>
#include <Concepts/SameAs.hpp>
#include <Templates/Invoke.hpp>
#include <Templates/Monadic.hpp>

#include <memory>
#include <type_traits>
#include <utility>

namespace Lumen
{

/**
 * @class TOptional
 * @brief Optional type
 * @tparam ValueType Type of the optional value
 */
template <class ValueType> class TOptional : public FMonadic
{
public:

    template <class NewValueType> using Rebind = TOptional<NewValueType>;

public:

    /** @brief Default constructor */
    constexpr TOptional () noexcept : Dummy( 0 )
    {
        /** Empty */
    }

    /** @brief Copy constructor from value */
    constexpr explicit TOptional ( const ValueType &InValue ) noexcept( std::is_nothrow_copy_constructible_v<ValueType> )
        : Value( InValue ), bHasValue( true )
    {
        /** Empty */
    }

    /** @brief Move constructor from value */
    constexpr explicit TOptional ( ValueType &&InValue ) noexcept( std::is_nothrow_move_constructible_v<ValueType> )
        : Value( std::move( InValue ) ), bHasValue( true )
    {
        /** Empty */
    }

    /** @brief Emplace construction from a function */
    template <class Function, class Arguments>
    constexpr TOptional ( FEmplaceTag LUMEN_UNUSED InTag, Function &&Func, Arguments &&Args ) noexcept(
        std::is_nothrow_invocable_v<Function, Arguments> &&
        std::is_nothrow_constructible_v<ValueType, std::invoke_result_t<Function, Arguments>> )
        : Value( Invoke( std::forward<Function>( Func ), std::forward<Arguments>( Args ) ) ), bHasValue( true )
    {
        /** Empty */
    }

public:

    constexpr TOptional ( const TOptional & ) = default;

    /** @brief Copy constructor */
    constexpr TOptional ( const TOptional &InOptional ) noexcept( std::is_nothrow_copy_constructible_v<ValueType> )
        requires( not std::is_trivially_copy_constructible_v<ValueType> && std::is_copy_constructible_v<ValueType> )
        : Dummy( 0 )
    {
        if ( InOptional.bHasValue )
        {
            std::construct_at( std::addressof( Value ), InOptional.Value );
            bHasValue = true;
        }
    }

    constexpr TOptional ( TOptional && ) = default;

    /** @brief Move constructor */
    constexpr TOptional ( TOptional &&InOptional ) noexcept( std::is_nothrow_move_constructible_v<ValueType> )
        requires( not std::is_trivially_move_constructible_v<ValueType> && std::is_move_constructible_v<ValueType> )
        : Dummy( 0 )
    {
        if ( InOptional.bHasValue )
        {
            std::construct_at( std::addressof( Value ), std::move( InOptional.Value ) );
            bHasValue = true;
        }
    }

    /** @brief Converting copy constructor (implicit if ValueType is implicitly constructible from Other) */
    template <class Other>
        requires( not Concepts::CSameAs<Other, ValueType> ) && Concepts::CConstructibleFrom<ValueType, const Other &>
    constexpr explicit( not Concepts::CConvertibleTo<const Other &, ValueType> )
        TOptional( const TOptional<Other> &InOptional ) noexcept( std::is_nothrow_constructible_v<ValueType, const Other &> )
        : Dummy( 0 )
    {
        if ( InOptional.HasValue() )
        {
            std::construct_at( std::addressof( Value ), *InOptional );
            bHasValue = true;
        }
    }

    /** @brief Converting move constructor (implicit if ValueType is implicitly constructible from Other) */
    template <class Other>
        requires( not Concepts::CSameAs<Other, ValueType> ) && Concepts::CConstructibleFrom<ValueType, Other &&>
    constexpr explicit( not Concepts::CConvertibleTo<Other &&, ValueType> )
        TOptional( TOptional<Other> &&InOptional ) noexcept( std::is_nothrow_constructible_v<ValueType, Other &&> )
        : Dummy( 0 )
    {
        if ( InOptional.HasValue() )
        {
            std::construct_at( std::addressof( Value ), *std::move( InOptional ) );
            bHasValue = true;
        }
    }

    constexpr TOptional &operator=( const TOptional & ) = default;

    /** @brief Copy assignment operator */
    constexpr TOptional &operator=( const TOptional &InOptional ) noexcept( std::is_nothrow_copy_constructible_v<ValueType> &&
                                                                            std::is_nothrow_copy_assignable_v<ValueType> )
        requires( not( std::is_trivially_copy_constructible_v<ValueType> && std::is_trivially_copy_assignable_v<ValueType> &&
                       std::is_trivially_destructible_v<ValueType> ) &&
                  std::is_copy_constructible_v<ValueType> && std::is_copy_assignable_v<ValueType> )
    {
        if ( this == std::addressof( InOptional ) )
        {
            return *this;
        }

        if ( bHasValue and InOptional.bHasValue )
        {
            Value = InOptional.Value;
        }
        else if ( bHasValue )
        {
            Reset();
        }
        else if ( InOptional.bHasValue )
        {
            std::construct_at( std::addressof( Value ), InOptional.Value );
            bHasValue = true;
        }
        return *this;
    }

    constexpr TOptional &operator=( TOptional && ) = default;

    /** @brief Move assignment operator */
    constexpr TOptional &operator=( TOptional &&InOptional ) noexcept( std::is_nothrow_move_constructible_v<ValueType> &&
                                                                       std::is_nothrow_move_assignable_v<ValueType> )
        requires( not( std::is_trivially_move_constructible_v<ValueType> && std::is_trivially_move_assignable_v<ValueType> &&
                       std::is_trivially_destructible_v<ValueType> ) &&
                  std::is_move_constructible_v<ValueType> && std::is_move_assignable_v<ValueType> )
    {
        if ( this == std::addressof( InOptional ) )
        {
            return *this;
        }

        if ( bHasValue and InOptional.bHasValue )
        {
            Value = std::move( InOptional.Value );
        }
        else if ( bHasValue )
        {
            Reset();
        }
        else if ( InOptional.bHasValue )
        {
            std::construct_at( std::addressof( Value ), std::move( InOptional.Value ) );
            bHasValue = true;
        }
        return *this;
    }

    constexpr ~TOptional () = default;

    /** @brief Destructor */
    constexpr ~TOptional () noexcept( std::is_nothrow_destructible_v<ValueType> )
        requires( not std::is_trivially_destructible_v<ValueType> )
    {
        Reset();
    }

public:

    /** @return True if has value otherwise false */
    [[nodiscard]] constexpr Bool HasValue () const noexcept
    {
        return bHasValue;
    }

    [[nodiscard]] constexpr explicit operator Bool () const noexcept
    {
        return bHasValue;
    }

    /** @brief Destroy the contained value, making the optional empty. */
    constexpr void Reset () noexcept( std::is_nothrow_destructible_v<ValueType> )
    {
        if ( bHasValue )
        {
            std::destroy_at( std::addressof( Value ) );
            bHasValue = false;
        }
    }

    /** @brief Emplace a value in place (destroys any existing value first). */
    template <class... Args>
    constexpr ValueType &Emplace ( Args &&...InArgs ) noexcept( std::is_nothrow_constructible_v<ValueType, Args...> )
    {
        Reset();
        std::construct_at( std::addressof( Value ), std::forward<Args>( InArgs )... );
        bHasValue = true;
        return Value;
    }

    /** @return Reference to value */
    constexpr decltype( auto ) operator*( this auto &&Self ) noexcept
    {
        LUMEN_ASSERT( Self.bHasValue );
        return ( std::forward<decltype( Self )>( Self ).Value ); /** NOLINT(readability-redundant-parentheses) */
    }

    constexpr auto *operator->( this auto &&Self ) noexcept
    {
        LUMEN_ASSERT( Self.bHasValue );
        return std::addressof( Self.Value );
    }

    /** @brief Monadic Hook */
    template <class Function, class Arguments>
    constexpr static TOptional MonadicEmplace ( Function &&Func, Arguments &&Args ) noexcept(
        noexcept( TOptional( FEmplaceTag{}, std::forward<Function>( Func ), std::forward<Arguments>( Args ) ) ) )
    {
        return TOptional( FEmplaceTag{}, std::forward<Function>( Func ), std::forward<Arguments>( Args ) );
    }

    /** @brief Releases the value after an rvalue monadic result has been constructed. */
    constexpr void MonadicConsume () noexcept( std::is_nothrow_destructible_v<ValueType> )
    {
        Reset();
    }

private:

    union
    {
        ValueType Value;
        Byte Dummy;
    };

    Bool bHasValue = false;
};

template <typename Type> inline constexpr Bool IsOptionalV                  = false;
template <typename Type> inline constexpr Bool IsOptionalV<TOptional<Type>> = true;

} // namespace Lumen

#include <Templates/Inline/ResultMacros.inl>

/** @brief Unwraps an optional value, or returns an empty optional from the enclosing function. */
#define LUMEN_OPTIONAL( Var, Expr ) LUMEN_DETAIL_UNWRAP_IMPL( Var##LumenOptionalPriv, Var, Expr, {} )

/**
 * @brief Unwraps an optional value, or maps its absence to an error in a TExpected-returning function.
 *
 * LUMEN_OPTIONAL_AS( Display, Library.FindPipeline( "Display" ),
 *                    MakeRenderError( "Lumina shader program 'Display' is unavailable." ) );
 */
#define LUMEN_OPTIONAL_AS( Var, Expr, Error )                                                                                    \
    LUMEN_DETAIL_UNWRAP_IMPL( Var##LumenOptionalAsPriv, Var, Expr, Lumen::Internal::PropagateError( Error ) )

/** @brief Evaluates an optional expression and returns an empty optional on absence. */
#define LUMEN_TRY_OPTIONAL( Expr ) LUMEN_DETAIL_TRY_IMPL( LumenOptionalPriv, Expr, {} )

/** @brief Treats TOptional<Error> as an error channel: has value => error, empty => success. */
#define LUMEN_TRY_OPTIONAL_ERROR( Expr )                                                                                         \
    do                                                                                                                           \
    {                                                                                                                            \
        auto &&LumenOptionalError_ = ( Expr );                                                                                   \
        if ( static_cast<::Lumen::Bool>( LumenOptionalError_ ) ) [[unlikely]]                                                             \
        {                                                                                                                        \
            return Lumen::Internal::PropagateError( *std::forward<decltype( LumenOptionalError_ )>( LumenOptionalError_ ) );     \
        }                                                                                                                        \
    } while ( false )
