/**
 * @file ScriptValue.hpp
 * @brief Values crossing the script boundary: documents, C++ objects and callables. No VM is known here.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>

#include <Parser/ParserDeserialize.hpp>
#include <Parser/ParserSerialize.hpp>
#include <Parser/ParserValue.hpp>

#include <Script/ScriptError.hpp>

#include <String/StringView.hpp>

#include <Templates/Hash.hpp>

namespace Lumen
{

namespace Script
{

    /** @brief A script value is a parser document whose Opaque nodes hold objects and callables, at any depth. */
    using FValue = Parser::FParserValue;

    /* */

    /**
     * @class ICallable
     * @brief A function crossing the boundary in either direction (script closure or C++ thunk).
     */
    class CORE_EXPORT ICallable : public Parser::IParserOpaque
    {
    public:

        [[nodiscard]] virtual TScriptResult<FValue> Call ( TSpan<const FValue> InArguments ) noexcept = 0;

        [[nodiscard]] UInt64 GetTypeToken () const noexcept final;
        [[nodiscard]] FStringView GetTypeName () const noexcept final;
    };

    /* */

    /**
     * @struct FMethod
     * @brief One script-visible method of an object type; build it with MakeMethod.
     */
    struct FMethod final
    {
        FStringView Name;
        TScriptResult<FValue> ( *Invoke )( void *InInstance, TSpan<const FValue> InArguments ) noexcept = nullptr;
    };

    /**
     * @struct FObjectType
     * @brief Static description of a script-visible C++ type.
     */
    struct FObjectType final
    {
        FStringView Name;
        UInt64 TypeToken = 0ULL;
        TSpan<const FMethod> Methods;
    };

    /**
     * @struct TObjectTraits
     * @brief Specialize next to a type to pass it by reference: `static constexpr FStringView Name`, and
     *        optionally `static constexpr TArray<FMethod, N> Methods`.
     */
    template <typename TObject> struct TObjectTraits;

    /** @brief A type whose TObjectTraits is specialized. */
    template <typename TObject>
    concept CScriptObject = requires { TObjectTraits<std::remove_cvref_t<TObject>>::Name; };

    /* */

    /**
     * @class FScriptObject
     * @brief A C++ value shared with scripts; copying the document node shares it.
     */
    class CORE_EXPORT FScriptObject : public Parser::IParserOpaque
    {
    public:

        explicit FScriptObject ( const FObjectType &InType ) noexcept;

        [[nodiscard]] const FObjectType &GetType () const noexcept;
        [[nodiscard]] virtual void *GetInstance () noexcept = 0;

        [[nodiscard]] UInt64 GetTypeToken () const noexcept final;
        [[nodiscard]] FStringView GetTypeName () const noexcept final;

    private:

        const FObjectType &Type;
    };

    /** @brief Wraps a copy (for a lease: a share) of InInstance. */
    template <CScriptObject TObject> [[nodiscard]] FValue MakeObjectValue ( TObject InInstance ) noexcept;

    /** @brief The object held by InValue, or empty. */
    [[nodiscard]] CORE_EXPORT TSharedPtr<FScriptObject> FindObject ( const FValue &InValue ) noexcept;

    /** @brief The callable held by InValue, or empty. */
    [[nodiscard]] CORE_EXPORT TSharedPtr<ICallable> FindCallable ( const FValue &InValue ) noexcept;

    /** @brief One console literal: JSON when it parses ({..}, [..], 1.5, true), otherwise a String. */
    [[nodiscard]] CORE_EXPORT FValue ParseLiteral ( FStringView InText ) noexcept;

} // namespace Script

namespace Parser
{

    /** @brief Script objects travel as Opaque nodes and are checked by type on the way back. */
    template <Script::CScriptObject TObject> struct TParserBinding<TObject>
    {
        [[nodiscard]] static FParserValue Serialize ( const TObject &InValue );

        [[nodiscard]] static TParseResult<void>
        Deserialize ( const FParserValue &InNode, TObject &OutValue, FStringView InPath, const FDeserializeOptions &InOptions );
    };

} // namespace Parser

} // namespace Lumen

#include "Inline/ScriptValue.inl"
