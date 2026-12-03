/**
 * @file ShaderProgramState.hpp
 * @brief Private state of the named shader program library.
 */

#pragma once

#include <ShaderCompiler/ShaderCompiler.hpp>
#include <ShaderCompiler/ShaderProgramLibrary.hpp>

namespace Lumen
{

/**
 * @struct FProgramEntry
 * @brief Renderer resources and compiled outputs of one program.
 */
struct FProgramEntry final
{
    FRenderPipelineRef Pipeline;
    FRenderShaderRef VertexShader;
    FRenderShaderRef PixelShader;
    FRenderBindingLayoutRef BindingLayout;
    FShaderCompileOutputRef CompiledVertex;
    FShaderCompileOutputRef CompiledPixel;
};

/**
 * @class FShaderProgramLibraryState
 * @brief Private state of the named shader program library.
 */
class FShaderProgramLibraryState final
{
public:

    TUniquePtr<FShaderCompiler> Compiler;
    TMap<FString, FProgramEntry> Programs;
    TMap<UInt64, FRenderBindingLayoutRef> Layouts;
};

} // namespace Lumen
