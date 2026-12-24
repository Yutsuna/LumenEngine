/**
 * @file ScriptSchema.inl
 * @brief Schema walk, mirroring the serializer's dispatch.
 */

#pragma once

#include <Script/ScriptSchema.hpp>

#include <Algo/ForEach.hpp>

/**
 * Private
 */

namespace Lumen
{

namespace Script
{

    namespace Internal
    {

        template <typename TValue> inline constexpr Bool bIsSharedPtr                       = false;
        template <typename TObject> inline constexpr Bool bIsSharedPtr<TSharedPtr<TObject>> = true;

        /** @brief Types whose default value is worth showing: scalars, enums, strings and self-contained bindings. */
        template <typename TValue>
        concept CShownDefault =
            Concepts::CIsArithmetic<TValue> or std::is_enum_v<TValue> or Concepts::CConvertibleTo<const TValue &, FStringView> or
            ( Parser::CParserBound<TValue> and not CScriptObject<TValue> and not bIsSharedPtr<TValue> and not requires {
                typename Parser::TParserBinding<TValue>::FElement;
            } and not requires { typename Parser::TParserBinding<TValue>::FPatched; } );

        /* */

        inline FValue MakeSchemaNode ( const FStringView InType ) noexcept
        {
            FValue Node = FValue::MakeObject();
            Node.Append( "Type", FValue::MakeString( FString( InType ) ) );
            return Node;
        }

        /* */

        /** @brief Marks every field InOutNode describes "Optional", down through its nested objects. */
        inline void MarkFieldsOptional ( FValue &InOutNode ) noexcept
        {
            FValue *const Fields = InOutNode.Find( "Fields" );
            if ( Fields == nullptr )
            {
                return;
            }
            Algo::ForEach( Fields->Items, [] ( FValue &InOutField )
            {
                if ( not InOutField.HasKey( "Optional" ) )
                {
                    InOutField.Append( "Optional", FValue::MakeBool( true ) );
                }
                MarkFieldsOptional( InOutField );
            } );
        }

        /* */

        template <typename TValue, typename... TAncestors> FValue DescribeValue () noexcept
        {
            using Bare = std::remove_cvref_t<TValue>;

            if constexpr ( ( Concepts::CSameAs<Bare, TAncestors> or ... ) )
            {
                return MakeSchemaNode( Meta::TypeName<Bare>() );
            }
            else if constexpr ( Concepts::CSameAs<Bare, FValue> )
            {
                return MakeSchemaNode( "Any" );
            }
            else if constexpr ( CScriptObject<Bare> )
            {
                return MakeSchemaNode( TObjectTraits<Bare>::Name );
            }
            else if constexpr ( bIsSharedPtr<Bare> )
            {
                return MakeSchemaNode( Concepts::CSameAs<Bare, TSharedPtr<ICallable>> ? "Function" : "native-only" );
            }
            else if constexpr ( requires { typename Parser::TParserBinding<Bare>::FElement; } )
            {
                FValue Node = MakeSchemaNode( "Array" );
                Node.Append( "Element", DescribeValue<typename Parser::TParserBinding<Bare>::FElement, TAncestors..., Bare>() );
                return Node;
            }
            else if constexpr ( requires { typename Parser::TParserBinding<Bare>::FPatched; } )
            {
                FValue Node = DescribeValue<typename Parser::TParserBinding<Bare>::FPatched, TAncestors..., Bare>();
                MarkFieldsOptional( Node );
                return Node;
            }
            else if constexpr ( Parser::CParserBound<Bare> )
            {
                return MakeSchemaNode( Meta::TypeName<Bare>() );
            }
            else if constexpr ( Concepts::CIsBool<Bare> )
            {
                return MakeSchemaNode( "Bool" );
            }
            else if constexpr ( std::is_enum_v<Bare> )
            {
                FValue Node  = MakeSchemaNode( Meta::TypeName<Bare>() );
                FValue Names = FValue::MakeArray();
                Meta::ForEachEnumerator<Bare>( [&Names] ( const FStringView InName, const Bare /** InValue */ )
                {
                    Names.Items.push_back( FValue::MakeString( FString( InName ) ) );
                } );
                Node.Append( "Values", std::move( Names ) );
                return Node;
            }
            else if constexpr ( Concepts::CConvertibleTo<const Bare &, FStringView> )
            {
                return MakeSchemaNode( "String" );
            }
            else if constexpr ( IsOptionalV<Bare> )
            {
                FValue Node = DescribeValue<decltype( *std::declval<Bare &>() ), TAncestors..., Bare>();
                Node.Append( "Optional", FValue::MakeBool( true ) );
                return Node;
            }
            else if constexpr ( requires { typename Bare::value_type; } )
            {
                FValue Node = MakeSchemaNode( "Array" );
                Node.Append( "Element", DescribeValue<typename Bare::value_type, TAncestors..., Bare>() );
                return Node;
            }
            else if constexpr ( Meta::CReflected<Bare> )
            {
                FValue Node   = MakeSchemaNode( Meta::TypeName<Bare>() );
                FValue Fields = FValue::MakeObject();
                Bare Defaults{};
                Meta::ForEachMember( Defaults, [&Fields] ( const FStringView InName, const auto &InField )
                {
                    using FField = std::remove_cvref_t<decltype( InField )>;
                    FValue Field = DescribeValue<FField, TAncestors..., Bare>();
                    if constexpr ( CShownDefault<FField> )
                    {
                        Field.Append( "Default", Parser::Serialize( InField ) );
                    }
                    Fields.Append( FString( InName ), std::move( Field ) );
                } );
                Node.Append( "Fields", std::move( Fields ) );
                return Node;
            }
            else
            {
                return MakeSchemaNode( Meta::TypeName<Bare>() );
            }
        }

    } // namespace Internal

} // namespace Script

} // namespace Lumen

/**
 * Public
 */

template <Lumen::Script::CMarshalable TValue> Lumen::Script::FValue Lumen::Script::DescribeType () noexcept
{
    return Internal::DescribeValue<TValue>();
}
