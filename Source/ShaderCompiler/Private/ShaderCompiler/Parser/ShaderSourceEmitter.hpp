/**
 * @file ShaderSourceEmitter.hpp
 * @brief Writes expanded shader source lines and optional #line transitions.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

/**
 * @class FShaderSourceEmitter
 * @brief Owns no source text and appends expanded lines to a caller-owned string.
 */
class FShaderSourceEmitter final
{
public:

    FShaderSourceEmitter ( FString &InOutSource, Bool bInLineDirectives ) noexcept;

public:

    void EmitLine ( FStringView InLine ) noexcept;
    void EmitBlankLine () noexcept;

    /** @brief Starts a new source string at its first line. */
    void BeginSource ( UInt32 InSourceId ) noexcept;

    /** @brief Restores a parent source string after an expanded include. */
    void ResumeSource ( UInt32 InSourceId, UInt32 InLine ) noexcept;

private:

    void EmitLineDirective ( UInt32 InLine, UInt32 InSourceId ) noexcept;

private:

    FString &Source;
    Bool bLineDirectives;
};

} // namespace Lumen
