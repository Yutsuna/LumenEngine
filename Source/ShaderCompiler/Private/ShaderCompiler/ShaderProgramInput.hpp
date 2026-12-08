/**
 * @file ShaderProgramInput.hpp
 * @brief Builds one stage compile input from a declarative program description.
 */

#pragma once

#include <Memory/Span.hpp>

#include <ShaderCompiler/ShaderCompilerTypes.hpp>
#include <ShaderCompiler/ShaderProgramLibrary.hpp>

namespace Lumen
{

/**
 * @brief Builds the compile input of one stage, merging the base environment under the program's own.
 * @details Search roots are appended after the program's include directories, so a program
 *          directory always shadows a shared root of the same include name.
 */
[[nodiscard]] inline FShaderCompileInput MakeShaderCompileInput ( const FShaderProgramDesc &InProgram,
                                                                  const FStringView InSourceFile,
                                                                  const ERenderShaderStage InStage,
                                                                  const FShaderCompilerEnvironment &InBaseEnvironment = {},
                                                                  const TSpan<const FString> InSearchRoots = {} ) noexcept
{
    FShaderCompileInput Input;
    Input.VirtualSourceFile = FString( InSourceFile );
    Input.Stage             = InStage;
    Input.EntryPoint        = InProgram.EntryPoint;
    Input.Flags             = EShaderCompileFlags::LineDirectives;

    Input.IncludeDirectories = InProgram.IncludeDirectories;
    for ( const FString &Root : InSearchRoots )
    {
        Input.IncludeDirectories.push_back( Root );
    }

    Input.Environment = InBaseEnvironment;
    for ( const auto &[Name, Value] : InProgram.Defines )
    {
        Input.Environment.Definitions.insert_or_assign( Name, Value );
    }
    for ( const auto &[Name, Value] : InProgram.VirtualIncludes )
    {
        Input.Environment.VirtualIncludes.insert_or_assign( Name, Value );
    }
    return Input;
}

} // namespace Lumen
