/**
 * @file ParserCommandLine.hpp
 * @brief Command-line reader producing a FParserValue tree.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <Parser/ParserError.hpp>
#include <Parser/ParserValue.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @brief Builds a DOM from "--Section.Field=Value" arguments (dotted schema paths).
     *        Bare "--Section.Flag" means "true".
     *        Deserialize coerces them with FDeserializeOptions::bCoerceStrings.
     *        Repeated options: last one wins.
     *        Argv[0] (program name) is skipped.
     */
    [[nodiscard]] CORE_EXPORT TParseResult<FParserValue> ReadCommandLine ( Int32 Argc, const AnsiChar *Argv[] );

} // namespace Parser

} // namespace Lumen
