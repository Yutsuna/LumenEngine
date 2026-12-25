/**
 * @file Reflection.hpp
 * @brief C++26 static reflection helpers over aggregates.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Concepts/SameAs.hpp>
#include <Templates/Vector.hpp>

#include <type_traits>
#include <variant>

#if __has_include( <meta> ) && defined( __cpp_expansion_statements )
    #include <meta>
    #define LUMEN_HAS_REFLECTION 1
#else
    #define LUMEN_HAS_REFLECTION 0
#endif

namespace Lumen
{

namespace Meta
{

    namespace Internal
    {
        /** @brief The one field name reflection skips: source-location plumbing. */
        inline constexpr FStringView HiddenField = "Loc";

#if LUMEN_HAS_REFLECTION
        /** @brief Semantic fields of InType, those of its bases first, so a type that extends another reads as one object. */
        consteval TVector<std::meta::info> CollectMembers ( const std::meta::info InType )
        {
            TVector<std::meta::info> Members;
            for ( const std::meta::info Base : std::meta::bases_of( InType, std::meta::access_context::unchecked() ) )
            {
                for ( const std::meta::info Member : CollectMembers( std::meta::type_of( Base ) ) )
                {
                    Members.push_back( Member );
                }
            }
            for ( const std::meta::info Member :
                  std::meta::nonstatic_data_members_of( InType, std::meta::access_context::unchecked() ) )
            {
                if ( std::meta::identifier_of( Member ) != HiddenField )
                {
                    Members.push_back( Member );
                }
            }
            return Members;
        }
#endif
    } // namespace Internal

    /** @brief A type is Reflected when field iteration can walk it: an aggregate class. */
    template <typename TObject>
    concept CReflected = std::is_class_v<std::remove_cvref_t<TObject>> && std::is_aggregate_v<std::remove_cvref_t<TObject>>;

    /** @brief Invoke Callback( Name, FieldRef ) for each semantic field, in declaration order. */
    template <CReflected TObject, typename TFunc> constexpr void ForEachMember ( TObject &Object, TFunc &&Callback )
    {
#if LUMEN_HAS_REFLECTION
        using Bare                    = std::remove_cvref_t<TObject>;
        static constexpr auto Members = std::define_static_array( Internal::CollectMembers( ^^Bare ) );

        template for ( constexpr auto Member : Members )
        {
            Callback( std::define_static_string( std::meta::identifier_of( Member ) ), Object.[:Member:] );
        }
#else
        static_cast<void>( Object );
        static_cast<void>( Callback );
#endif
    }

    /** @brief Whether InPredicate.template operator()<FMember>() holds for the type of every semantic field. */
    template <CReflected TObject, typename TPredicate> [[nodiscard]] consteval Bool AllMemberTypes ( TPredicate InPredicate )
    {
        Bool bAll = true;
        /**
         * INFO: A type without fields never calls it.
         */
        static_cast<void>( InPredicate );
#if LUMEN_HAS_REFLECTION
        using Bare                    = std::remove_cvref_t<TObject>;
        static constexpr auto Members = std::define_static_array( Internal::CollectMembers( ^^Bare ) );

        template for ( constexpr auto Member : Members )
        {
            using FMember = typename[:std::meta::type_of( Member ):];
            bAll          = bAll and InPredicate.template operator()<FMember>();
        }
#endif
        return bAll;
    }

    /** @brief Number of semantic fields ForEachMember will visit. */
    template <CReflected TObject> [[nodiscard]] consteval USize MemberCount ()
    {
#if LUMEN_HAS_REFLECTION
        return Internal::CollectMembers( ^^std::remove_cvref_t<TObject> ).size();
#else
        return 0;
#endif
    }

    /** @brief Enumerator name of Value, or "<unknown>" for out-of-range values. */
    template <typename TEnum>
        requires std::is_enum_v<TEnum>
    [[nodiscard]] constexpr FStringView EnumName ( TEnum Value ) noexcept
    {
#if LUMEN_HAS_REFLECTION
        template for ( constexpr auto Enumerator : std::define_static_array( std::meta::enumerators_of( ^^TEnum ) ) )
        {
            if ( Value == [:Enumerator:] )
            {
                return std::meta::identifier_of( Enumerator );
            }
        }
        return "<unknown>";
#else
        static_cast<void>( Value );
        return "<unknown>";
#endif
    }

    /** @brief Qualified enumerator name of Value ("EColor::Red"), or "<unknown>" for out-of-range values. */
    template <typename TEnum>
        requires std::is_enum_v<TEnum>
    [[nodiscard]] constexpr FStringView EnumQualifiedName ( TEnum Value ) noexcept
    {
#if LUMEN_HAS_REFLECTION
        template for ( constexpr auto Enumerator : std::define_static_array( std::meta::enumerators_of( ^^TEnum ) ) )
        {
            if ( Value == [:Enumerator:] )
            {
                return std::define_static_string( FString( std::meta::identifier_of( ^^TEnum ) ) +
                                                  "::" + std::meta::identifier_of( Enumerator ) );
            }
        }
        return "<unknown>";
#else
        static_cast<void>( Value );
        return "<unknown>";
#endif
    }

    /** @brief Unqualified type name of T ("FEngineConfig", "FString"), aliases resolved. */
    template <typename TType> [[nodiscard]] consteval FStringView TypeName ()
    {
#if LUMEN_HAS_REFLECTION
        constexpr std::meta::info Type = std::meta::dealias( ^^std::remove_cvref_t<TType> );
        constexpr FStringView Name =
            std::meta::has_identifier( Type ) ? std::meta::identifier_of( Type ) : std::meta::display_string_of( Type );
        return Name;
#else
        return "Unknown";
#endif
    }

    /** @brief Type name of the active alternative of a variant (monostate → "None"). */
    template <typename... Alts> [[nodiscard]] constexpr FStringView ActiveName ( const std::variant<Alts...> &Node )
    {
#if LUMEN_HAS_REFLECTION
        return std::visit( [] ( const auto &Alt ) -> FStringView
        {
            using TObject = std::remove_cvref_t<decltype( Alt )>;
            if constexpr ( Concepts::CSameAs<TObject, std::monostate> )
            {
                return "None";
            }
            else
            {
                return TypeName<TObject>();
            }
        }, Node );
#else
        static_cast<void>( Node );
        return "Unknown";
#endif
    }

    /**
     * @brief Invoke Callback( Name, Value ) for each enumerator of TEnum, in declaration order.
     */
    template <typename TEnum, typename TFunc>
        requires std::is_enum_v<TEnum>
    constexpr void ForEachEnumerator ( TFunc &&Callback ) noexcept
    {
#if LUMEN_HAS_REFLECTION
        template for ( constexpr auto Enumerator : std::define_static_array( std::meta::enumerators_of( ^^TEnum ) ) )
        {
            Callback( FStringView( std::meta::identifier_of( Enumerator ) ), [:Enumerator:] );
        }
#else
        static_cast<void>( Callback );
#endif
    }

} // namespace Meta

} // namespace Lumen
