/**
 * @file ShaderProgramLibrary.hpp
 * @brief Declarative named shader programs turned into neutral Renderer pipelines.
 */

#pragma once

#include <Execution/RenderFeature.hpp>

#include <ShaderCompiler/ShaderCompiler.hpp>
#include <ShaderCompilerExport.hpp>

namespace Lumen
{

struct FProgramEntry;
class FShaderProgramLibraryState;

/**
 * @struct FShaderProgramDesc
 * @brief Declarative description of one named vertex/pixel program.
 */
struct SHADERCOMPILER_EXPORT FShaderProgramDesc final
{
    FString Name;
    FString VertexSourceFile;
    FString PixelSourceFile;
    FString EntryPoint         = "main";
    ERenderFormat TargetFormat = ERenderFormat::RGBA8Unorm;
    TVector<FString> IncludeDirectories;
    TMap<FString, FString> Defines;
};

/**
 * @class FShaderProgramLibrary
 * @brief Named, engine-compiled shader programs and their renderer resources.
 */
class SHADERCOMPILER_EXPORT FShaderProgramLibrary final
{
public:

    FShaderProgramLibrary () noexcept;
    ~FShaderProgramLibrary () noexcept;

    FShaderProgramLibrary ( const FShaderProgramLibrary & )           = delete;
    FShaderProgramLibrary &operator=( const FShaderProgramLibrary & ) = delete;

    /** @brief Compiles every declared program and creates its neutral GPU resources. */
    [[nodiscard]] FRenderExtensionExpected Initialize ( IRenderFeatureHost &InHost,
                                                        const TVector<FShaderProgramDesc> &InPrograms ) noexcept;

    [[nodiscard]] TOptional<FRenderPipelineRef> FindPipeline ( FStringView InProgramName ) const noexcept;
    [[nodiscard]] TOptional<FRenderShaderRef> FindShader ( FStringView InProgramName, ERenderShaderStage InStage ) const noexcept;
    [[nodiscard]] TOptional<FShaderCompileOutputRef> FindCompiledShader ( FStringView InProgramName,
                                                                          ERenderShaderStage InStage ) const noexcept;
    /** @brief Returns the binding layout assembled for one named program. */
    [[nodiscard]] TOptional<FRenderBindingLayoutRef> FindBindingLayout ( FStringView InProgramName ) const noexcept;

private:

    /** @brief Returns one named entry, or null when the program is unknown. */
    [[nodiscard]] const FProgramEntry *FindProgram ( FStringView InProgramName ) const noexcept;

    TUniquePtr<FShaderProgramLibraryState> State;
};

} // namespace Lumen
