/**
 * @file ParserPatch.hpp
 * @brief A partial value: the fields a document names, to be applied over a value that already exists.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Parser/ParserBinding.hpp>
#include <Parser/ParserDeserialize.hpp>
#include <Parser/ParserError.hpp>
#include <Parser/ParserSerialize.hpp>
#include <Parser/ParserValue.hpp>

#include <String/StringView.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @class TPatch
     * @brief Changes to a TValue: the named fields are replaced, every other one keeps its current value.
     * @details Nested objects are patched field by field; an array or an optional is replaced as a whole. A default
     *          constructed patch changes nothing. Read one from any document or script through its TParserBinding:
     *          names and types are checked there, against TValue, so a typo fails before the patch is ever applied.
     *          TValue must own its data (no string view, no span).
     */
    template <CParsable TValue> class TPatch final
    {
    public:

        /** @brief The patch that gives every field of a TValue the value it has in InValue. */
        [[nodiscard]] static TPatch From ( const TValue &InValue ) noexcept;

        /** @brief InCurrent with the named fields replaced; ranges are the business of TValue, not checked here. */
        [[nodiscard]] TParseResult<TValue> ApplyTo ( TValue InCurrent ) const noexcept;

    private:

        friend struct TParserBinding<TPatch>;

        FParserValue Fields = FParserValue::MakeObject();
    };

    /* */

    /** @brief A patch is written as the object of its named fields; Null reads back as the empty patch. */
    template <CParsable TValue> struct TParserBinding<TPatch<TValue>>
    {
        /** @brief Type whose fields a patch names: what the script schema describes. */
        using FPatched = TValue;

        [[nodiscard]] static FParserValue Serialize ( const TPatch<TValue> &InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              TPatch<TValue> &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

} // namespace Parser

} // namespace Lumen

#include "Inline/ParserPatch.inl"
