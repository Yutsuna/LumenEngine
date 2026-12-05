/**
 * @file ShaderLineMap.hpp
 * @brief Maps expanded output lines back to original source locations through emitted #line directives.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

/**
 * @struct FShaderSourceLocation
 * @brief An original source location resolved from an output line.
 */
struct FShaderSourceLocation final
{
    FString File;
    UInt32 Line = 0U;
};

/**
 * @class FShaderLineMap
 * @brief One entry per #line transition.
 */
class FShaderLineMap final
{
public:

    /**
     * @brief Builds the map from expanded source and reports whether conditional directives are present.
     *
     * @param InSource Expanded (preprocessed) source text.
     * @param InSourceStrings Source-string-number to resolved-path table.
     * @param OutbHasConditionals Set when any #if/#ifdef/#ifndef/#elif/#else/#endif is seen.
     *
     * @return The line map seeded with the prelude segment.
     */
    [[nodiscard]] static FShaderLineMap
    Build ( FStringView InSource, const TMap<UInt32, FString> &InSourceStrings, Bool &OutbHasConditionals ) noexcept;

    /** @brief Resolves an output line to its original file and line. */
    [[nodiscard]] FShaderSourceLocation Resolve ( UInt32 InOutputLine ) const noexcept;

private:

    /**
     * @struct FEntry
     * @brief From OutputLine on, lines come from File starting at StartLine.
     */
    struct FEntry final
    {
        UInt32 OutputLine;
        UInt32 StartLine;
        FString File;
    };

    TVector<FEntry> Entries;
};

} // namespace Lumen
