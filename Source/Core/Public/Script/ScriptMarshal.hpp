/**
 * @file ScriptMarshal.hpp
 * @brief C++ values to FValue and back, the bindings of borrowed/callable/native-only types, and methods.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>

#include <Parser/ParserArena.hpp>

#include <Script/ScriptError.hpp>
#include <Script/ScriptValue.hpp>

#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Script
{

    /** @brief Owns what one call borrows: keep it alive as long as the arguments are used. */
    using FCallArena = Parser::FParserArena;

    /** @brief Whether TValue crosses the boundary (drives which bus topics become scriptable). */
    template <typename TValue>
    concept CMarshalable = Parser::CParsable<TValue>;

    /** @brief C++ to script; reflection is the schema, TParserBinding specializations come first. */
    template <CMarshalable TValue> [[nodiscard]] FValue ToValue ( const TValue &InValue ) noexcept;

    /**
     * @brief ToValue for a value the caller gives away: a binding with a static Take receives it, so a
     *        move-only owner can become a script object.
     */
    template <CMarshalable TValue>
        requires( not std::is_reference_v<TValue> )
    [[nodiscard]] FValue TakeValue ( TValue &&InValue ) noexcept;

    /**
     * @brief Script to C++, coercing strings (console input). Fields absent from InValue keep their default.
     * @param InArena Backs the views of the result.
     * @param InPath Names the value in diagnostics.
     */
    template <CMarshalable TValue>
    [[nodiscard]] TScriptResult<TValue>
    FromValue ( const FValue &InValue, FCallArena &InArena, FStringView InPath = {} ) noexcept;

    /**
     * @brief Declares the method InMethod of TObject (noexcept member function, const or not).
     * @details Arguments and result are marshaled; a TExpected result maps its error through ConvertError. The
     *          trailing FValue parameters may be left out by the caller: they are null then.
     */
    template <typename TObject, auto InMethod> [[nodiscard]] consteval FMethod MakeMethod ( FStringView InName ) noexcept;

} // namespace Script

namespace Parser
{

    /** @brief A string view borrows a copy owned by the arena. */
    template <> struct TParserBinding<FStringView>
    {
        [[nodiscard]] static FParserValue Serialize ( const FStringView &InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              FStringView &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

    /** @brief A span borrows a vector owned by the arena. */
    template <typename TElement> struct TParserBinding<TSpan<const TElement>>
    {
        using FElement = TElement;

        [[nodiscard]] static FParserValue Serialize ( const TSpan<const TElement> &InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              TSpan<const TElement> &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

    /** @brief Shared interfaces are native-only: written as Null, and only Null (or absence) reads back. */
    template <typename TObject> struct TParserBinding<TSharedPtr<TObject>>
    {
        [[nodiscard]] static FParserValue Serialize ( const TSharedPtr<TObject> &InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              TSharedPtr<TObject> &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

    /** @brief Callables are the one shared interface that does cross. */
    template <> struct TParserBinding<TSharedPtr<Script::ICallable>>
    {
        [[nodiscard]] static FParserValue Serialize ( const TSharedPtr<Script::ICallable> &InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              TSharedPtr<Script::ICallable> &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

} // namespace Parser

} // namespace Lumen

#include "Inline/ScriptMarshal.inl"
