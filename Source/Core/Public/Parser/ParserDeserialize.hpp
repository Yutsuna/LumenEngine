/**
 * @file ParserDeserialize.hpp
 * @brief Deserialization of C++ objects to a parsed FParserValue tree.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Meta/Reflection.hpp>

#include <Parser/ParserArena.hpp>
#include <Parser/ParserBinding.hpp>
#include <Parser/ParserError.hpp>
#include <Parser/ParserValue.hpp>

#include <Templates/Optional.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @struct FDeserializeOptions
     * @brief Knobs of Deserialize.
     */
    struct FDeserializeOptions
    {
        /** @brief Accept keys that match no field instead of failing (typos are then silently ignored). */
        Bool bAllowUnknownKeys = false;

        /** @brief Keys and Enumerators are matched case-insensitively. */
        Bool bNoCaseSensitive = true;

        /** @brief Accept String nodes for bool/number/enum targets (command line: everything is text). */
        Bool bCoerceStrings = false;

        /** @brief Storage for targets that borrow (views): set only when it outlives every use of the target. */
        FParserArena *Arena = nullptr;
    };

    /**
     * @brief Fills OutTarget from InNode, using static reflection as the schema.
     *
     * @param InNode The parsed value node to deserialize from.
     * @param OutTarget The target object to fill.
     * @param InOptions Deserialization options.
     */
    template <typename TTarget>
    [[nodiscard]] TParseResult<void>
    Deserialize ( const FParserValue &InNode, TTarget &OutTarget, const FDeserializeOptions &InOptions = {} );

    /* */

    namespace Internal
    {

        /** @brief "true"/"false" (case-insensitive) or "1"/"0". */
        TOptional<Bool> BoolFromString ( FStringView InText );

        /** @brief Enums accept names ("Vulkan", "EBackend::Vulkan", flags "A|B") or integers (flag combinations). */
        template <typename TEnum>
            requires std::is_enum_v<TEnum>
        TParseResult<void>
        DeserializeEnum ( const FParserValue &InNode, TEnum &OutValue, FStringView InPath, const FDeserializeOptions &InOptions );

        /** @brief Fill OutValue from InNode, dispatching on the field type. InPath = dotted schema path. */
        template <typename TValue>
        TParseResult<void> DeserializeValue ( const FParserValue &InNode,
                                              TValue &OutValue,
                                              FStringView InPath,
                                              const FDeserializeOptions &InOptions );

        /** @brief Mirrors the serializer's tagged shape: { "Type": Name, "Value": ... }. */
        template <typename... TAlternatives>
        TParseResult<void> DeserializeVariantAlternative ( const FParserValue &InValueNode,
                                                           std::variant<TAlternatives...> &OutValue,
                                                           FStringView InTypeName,
                                                           FStringView InPath,
                                                           const FDeserializeOptions &InOptions );

        /** @brief Case-(in)sensitive enumerator lookup by name. */
        template <typename TEnum>
            requires std::is_enum_v<TEnum>
        TOptional<TEnum> EnumeratorFromString ( FStringView InName, Bool bInNoCaseSensitive );

        /** @brief Joins a parent path and a field name with '.' ("Window.PosX"). */
        FString JoinPath ( FStringView InParent, FStringView InName );

        /** @brief Name comparison honouring the case-sensitivity option (keys, enumerators, variant tags). */
        Bool NameEquals ( FStringView InNameA, FStringView InNameB, Bool bInNoCaseSensitive );

        /** @brief TypeMismatch failure at InPath, expected InExpected. */
        TUnexpected<FParserError> Mismatch ( const FParserValue &InNode, FStringView InExpected, FStringView InPath );

        /** @brief Strict full-match from_chars (C++26: floating point included). */
        template <typename TValue> TOptional<TValue> ScalarFromString ( FStringView InText );

        /** @brief Exact sign+magnitude -> integer assignment, no floating point, covers Int64_MIN..UInt64_MAX. */
        template <typename TValue> Bool TryAssignInteger ( UInt64 InMagnitude, Bool bInNegative, TValue &OutValue );

    } // namespace Internal

} // namespace Parser

} // namespace Lumen

#include "Inline/ParserDeserialize.inl"
