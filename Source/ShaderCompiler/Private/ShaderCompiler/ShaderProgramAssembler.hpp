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
    FRenderPipelineRef Pipeline;
    UInt32 SlotCount     = 0U;
    UInt32 ConstantBytes = 0U;
    UInt64 LayoutKey     = 0ULL;
};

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
