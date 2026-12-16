/**
 * @file ParserBinding.hpp
 * @brief The one extension point of Serialize / Deserialize, and the maths types bound through it.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Concepts/ConvertibleTo.hpp>
#include <Concepts/Numeric.hpp>
#include <Concepts/SameAs.hpp>

#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>

#include <Meta/Reflection.hpp>

#include <Parser/ParserValue.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Variant.hpp>

namespace Lumen
{

namespace Parser
{

    struct FDeserializeOptions;

    /**
     * @struct TParserBinding
     * @brief Specialize next to a type that structural reflection cannot read or write.
     */
    template <typename TValue> struct TParserBinding;

    /** @brief A type whose TParserBinding is specialized. */
    template <typename TValue>
    concept CParserBound = requires { sizeof( TParserBinding<std::remove_cvref_t<TValue>> ); };

    /* */

    template <typename TValue> [[nodiscard]] FParserValue Serialize ( const TValue &InValue );

    namespace Internal
    {

        template <typename TValue>
        TParseResult<void> DeserializeValue ( const FParserValue &InNode,
                                              TValue &OutValue,
                                              FStringView InPath,
                                              const FDeserializeOptions &InOptions );

        /** @brief Compile-time mirror of the Serialize / Deserialize dispatch; TAncestors breaks recursive types. */
        template <typename TValue, typename... TAncestors> [[nodiscard]] consteval Bool IsParsable () noexcept;

    } // namespace Internal

    /** @brief Whether TValue can round-trip through the DOM; false instead of a hard compile error. */
    template <typename TValue>
    concept CParsable = Internal::IsParsable<std::remove_cvref_t<TValue>>();

    /* */

    /** @brief A vector is an array of exactly Dimension numbers. */
    template <typename TComponent, USize Dimension> struct TParserBinding<Maths::TVec<TComponent, Dimension>>
    {
        [[nodiscard]] static FParserValue Serialize ( const Maths::TVec<TComponent, Dimension> &InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              Maths::TVec<TComponent, Dimension> &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

    /* */

    /** @brief A matrix is an array of exactly Columns column vectors (column-major, like TMatrix). */
    template <typename TComponent, USize Rows, USize Columns> struct TParserBinding<Maths::TMatrix<TComponent, Rows, Columns>>
    {
        [[nodiscard]] static FParserValue Serialize ( const Maths::TMatrix<TComponent, Rows, Columns> &InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              Maths::TMatrix<TComponent, Rows, Columns> &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

} // namespace Parser

} // namespace Lumen

#include "Inline/ParserBinding.inl"
