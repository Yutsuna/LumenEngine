/**
 * @file ShaderIncludeExpander.hpp
 * @brief Stateful, per-run expansion of shader #include directives.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <ShaderCompiler/Parser/ShaderSourceEmitter.hpp>
#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

/**
 * @class FShaderIncludeExpander
 * @brief Expands one include tree while tracking cycles and original source locations.
 */
class FShaderIncludeExpander final
{
public:

    FShaderIncludeExpander ( const FShaderCompileInput &InInput,
                             Filesystem::IFileSystem &InFileSystem,
                             FShaderPreprocessOutput &InOutOutput,
                             FShaderSourceEmitter &InOutEmitter ) noexcept;

public:

    [[nodiscard]] FShaderCompileStatus
    ExpandRoot ( FStringView InSource, FStringView InRootPath, UInt32 InRootSourceId ) noexcept;

private:

    /**
     * @struct FIncludeFrame
     * @brief One file being expanded and the line currently processed in that file.
     */
    struct FIncludeFrame final
    {
        FString Path;
        UInt32 Line = 0U;
    };

    [[nodiscard]] FShaderCompileStatus Expand ( FStringView InSource, UInt32 InSourceId, UInt32 InDepth ) noexcept;

    [[nodiscard]] FShaderCompileStatus
    ExpandInclude ( FStringView InIncludeName, UInt32 InParentSourceId, UInt32 InParentLine, UInt32 InDepth ) noexcept;

    void AttachLocation ( FShaderCompileError &InOutError ) const noexcept;

    [[nodiscard]] FShaderCompileError
    MakeLocatedError ( EShaderIssueCode InCode, FStringView InMessage, FStringView InSubject ) const noexcept;

private:

    const FShaderCompileInput &Input;
    Filesystem::IFileSystem &FileSystem;
    FShaderPreprocessOutput &Output;
    FShaderSourceEmitter &Emitter;
    TVector<FIncludeFrame> Stack;
    UInt32 NextSourceId       = 0U;
    UInt32 IncludeCount       = 0U;
    Bool bRootVersionConsumed = false;
};

} // namespace Lumen
