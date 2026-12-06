/**
 * @file ShaderPreprocessor.hpp
 * @brief Include expansion, define prelude injection and #line mapping for shader sources.
 */

#pragma once

#include <Filesystem/IFileSystem.hpp>

#include <ShaderCompiler/Parser/ShaderPrelude.hpp>
#include <ShaderCompiler/Parser/ShaderSourceLoader.hpp>
#include <ShaderCompiler/ShaderCompilerInterface.hpp>
#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

template <class TObject> using FShaderPreprocessExpected = TExpected<TObject, FShaderCompileError>;

/**
 * @class FShaderPreprocessor
 * @brief Expands #include directives and hoists #version; every other directive is left to the GLSL driver.
 */
class FShaderPreprocessor final
{
public:

    /**
     * @brief Preprocesses one shader root source.
     * @param InInput Compilation request (defines, virtual includes, search directories).
     * @param InFileSystem Core filesystem used to load the root and resolve includes.
     * @return The expanded source, resolved-path include map and source-string-number table.
     */
    [[nodiscard]] FShaderPreprocessResult Run ( const FShaderCompileInput &InInput,
                                                Filesystem::IFileSystem &InFileSystem ) const noexcept;

private:

    /**
     * @struct FRootSourceContext
     * @brief Root source, its newline-normalized text and the prelude built from it.
     */
    struct FRootSourceContext
    {
        FShaderLoadedSource Root;
        FString Normalized;
        FShaderPrelude Prelude;
    };

    /**
     * @brief Loads the root source, normalizes newlines and builds the prelude.
     */
    [[nodiscard]] FShaderPreprocessExpected<FRootSourceContext>
    LoadRootContext ( const FShaderCompileInput &InInput, Filesystem::IFileSystem &InFileSystem ) const noexcept;

    /**
     * @brief Populates the include map, source-string table and dependency list from the root context.
     */
    void PopulateRootOutput ( FShaderPreprocessOutput &InOutOutput, const FRootSourceContext &InContext ) const noexcept;

    /**
     * @brief Detects a missing #version directive and emits a diagnostic; a hard error in strict mode.
     */
    [[nodiscard]] FShaderPreprocessExpected<void> ValidateVersionDirective ( FShaderPreprocessOutput &InOutOutput,
                                                                             const FRootSourceContext &InContext,
                                                                             const FShaderCompileInput &InInput ) const noexcept;

    /**
     * @brief Assembles prelude and expanded root source into the output.
     */
    [[nodiscard]] FShaderPreprocessExpected<void> EmitExpandedSource ( FShaderPreprocessOutput &InOutOutput,
                                                                       FRootSourceContext InContext,
                                                                       const FShaderCompileInput &InInput,
                                                                       Filesystem::IFileSystem &InFileSystem ) const noexcept;
};

} // namespace Lumen
