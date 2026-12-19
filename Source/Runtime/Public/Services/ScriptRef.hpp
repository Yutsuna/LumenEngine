/**
 * @file ScriptRef.hpp
 * @brief How a script names the target of a queued command: the weak reference behind a lease.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptMarshal.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @struct TScriptRefTraits
     * @brief Specialize next to a weak reference type (a strong Id, constructible from its lease) with
     *        `using FHandle = <lease type>;`.
     */
    template <typename TRef> struct TScriptRefTraits;

    /** @brief A weak reference type with a declared lease. */
    template <typename TRef>
    concept CScriptRef = requires { typename TScriptRefTraits<TRef>::FHandle; };

} // namespace Runtime

namespace Parser
{

    /** @brief Written as its identifier; read back from the lease object, or from the identifier. */
    template <Runtime::CScriptRef TRef> struct TParserBinding<TRef>
    {
        [[nodiscard]] static FParserValue Serialize ( const TRef &InValue );

        [[nodiscard]] static TParseResult<void>
        Deserialize ( const FParserValue &InNode, TRef &OutValue, FStringView InPath, const FDeserializeOptions &InOptions );
    };

} // namespace Parser

} // namespace Lumen

#include "Inline/ScriptRef.inl"
