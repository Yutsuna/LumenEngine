/**
 * @file ShaderPreprocessor.hpp
 * @brief Include expansion, define prelude injection and #line mapping for shader sources.
 */

#pragma once

#include <Filesystem/IFileSystem.hpp>

#include <ShaderCompiler/ShaderCompilerInterface.hpp>
#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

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
};

} // namespace Lumen
