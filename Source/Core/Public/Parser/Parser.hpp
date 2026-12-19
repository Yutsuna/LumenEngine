/**
 * @file Parser.hpp
 * @brief High-level entry points: text / file / command line -> reflected objects.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Parser/ParserCommandLine.hpp>
#include <Parser/ParserDeserialize.hpp>
#include <Parser/ParserJSON.hpp>
#include <Parser/ParserPath.hpp>
#include <Parser/ParserTOML.hpp>
#include <Parser/ParserYAML.hpp>

#include <String/String.hpp>

namespace Lumen
{

namespace Parser
{

    /** @brief Parse JSON text and overlay it onto OutTarget (absent keys keep their value). */
    template <typename TTarget>
    TParseResult<void> FromJSON ( FStringView InText, TTarget &OutTarget, const FDeserializeOptions &InOptions = {} );

    /** @brief Parse TOML text and overlay it onto OutTarget. */
    template <typename TTarget>
    TParseResult<void> FromTOML ( FStringView InText, TTarget &OutTarget, const FDeserializeOptions &InOptions = {} );

    /** @brief Parse YAML text and overlay it onto OutTarget. */
    template <typename TTarget>
    TParseResult<void> FromYAML ( FStringView InText, TTarget &OutTarget, const FDeserializeOptions &InOptions = {} );

    /** @brief Parse "--Section.Field=Value" arguments and overlay them onto OutTarget (string coercion on). */
    template <typename TTarget>
    TParseResult<void>
    FromCommandLine ( Int32 Argc, const AnsiChar *Argv[], TTarget &OutTarget, const FDeserializeOptions &InOptions = {} );

    /** @brief Dispatches on the file extension: .json, .toml, .yaml, .yml (case-insensitive). */
    template <typename TTarget>
    TParseResult<void>
    FromFile ( const Filesystem::FPath &InPath, TTarget &OutTarget, const FDeserializeOptions &InOptions = {} );

    /** @brief Extension dispatch through an injected filesystem instead of the process-wide default. */
    template <typename TTarget>
    TParseResult<void> FromFile ( Filesystem::IFileSystem &InFileSystem,
                                  const Filesystem::FPath &InPath,
                                  TTarget &OutTarget,
                                  const FDeserializeOptions &InOptions = {} );

    /** @brief Reflection-generated "--help" body: one line per leaf field with type and default. */
    template <typename TObject>
    [[nodiscard]] FString BuildCommandLineHelp ( const TObject &InDefaults, FStringView InOptionPrefix = "--" );

} // namespace Parser

} // namespace Lumen

#include "Inline/Parser.inl"
