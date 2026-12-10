/**
 * @file ShaderProgramAssembler.hpp
 * @brief Turns compiled shader outputs into neutral Renderer resources.
 */

#pragma once

#include <ShaderCompiler/ShaderProgramLibrary.hpp>

namespace Lumen
{

/**
 * @struct FAssembledProgram
 * @brief Renderer resources assembled for one compiled program.
 */
struct FAssembledProgram final
{
    FRenderShaderRef VertexShader;
    FRenderShaderRef PixelShader;
    FRenderBindingLayoutRef BindingLayout;
    FRenderBindingSetRef BindingSet;
    FRenderPipelineRef Pipeline;
    UInt32 ConstantBytes = 0U;
};

/**
 * @brief Reconciles the format and inline-constant block of one compiled vertex/pixel pair.
 * @details Single implementation shared by the program loader and the program assembler:
 *          both stages must share one format, and their inline-constant blocks must agree
 *          whenever both stages declare one (the larger size wins otherwise).
 */
[[nodiscard]] FShaderCompileStatus ReconcileProgramOutputs ( const FShaderCompileOutput &InVertex,
                                                             const FShaderCompileOutput &InPixel,
                                                             UInt32 &OutConstantBytes ) noexcept;

/**
 * @class FShaderProgramAssembler
 * @brief Maps compiled shader outputs to neutral Renderer descriptions.
 */
class FShaderProgramAssembler final
{
public:

    [[nodiscard]] static FRenderExtensionExpected Assemble ( const FShaderProgramDesc &InProgram,
                                                             const FShaderCompileOutput &InVertex,
                                                             const FShaderCompileOutput &InPixel,
                                                             IRenderFeatureHost &InHost,
                                                             FAssembledProgram &OutAssembled ) noexcept;
};

} // namespace Lumen
