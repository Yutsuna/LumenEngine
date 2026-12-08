/**
 * @file ShaderProgramLibrary.hpp
 * @brief Declarative named shader programs turned into neutral Renderer pipelines.
 */

#pragma once

#include <Renderer/Execution/RenderFeature.hpp>

#include <ShaderCompiler/ShaderCompiler.hpp>
#include <ShaderCompilerExport.hpp>

#include <Core/NonCopyable.hpp>

namespace Lumen
{

struct FProgramEntry;
class FShaderProgramLibraryState;

/**
 * @struct FShaderProgramDesc
 * @brief Declarative description of one named vertex/pixel program.
 * @details Only the uniform block named UniformBlock0 is reflected, and its std140 size becomes
 *          the pipeline's inline-constant block; samplers are discovered through
 *          layout(binding = N) declarations and merged by slot across both stages. Empty
 *          source files mean the `<Name>.vert` / `<Name>.frag` convention, resolved by
 *          FShaderProgramLoader under its search roots; FShaderProgramLibrary requires
 *          explicit files. VirtualIncludes overlay the loader-configured environment, per program.
 */
struct SHADERCOMPILER_EXPORT FShaderProgramDesc final
{
    FString Name                           = FString();
    FString VertexSourceFile               = FString();
    FString PixelSourceFile                = FString();
    FString EntryPoint                     = "main";
    ERenderFormat TargetFormat             = ERenderFormat::RGBA8Unorm;
    TVector<FString> IncludeDirectories    = TVector<FString>();
    TMap<FString, FString> Defines         = TMap<FString, FString>();
    TMap<FString, FString> VirtualIncludes = TMap<FString, FString>();
};

/**
 * @class FShaderProgramLibrary
 * @brief Named, engine-compiled shader programs and their renderer resources.
 */
class SHADERCOMPILER_EXPORT FShaderProgramLibrary final : public FNonCopyable
{
public:

    FShaderProgramLibrary () noexcept;
    ~FShaderProgramLibrary () noexcept;

public:

    /**
     * @brief Compiles every declared program and creates its neutral GPU resources.
     * @details InConfig replaces the compiler services (filesystem, backend, cache); the default
     *          config resolves sources through the process filesystem.
     */
    [[nodiscard]] FRenderExtensionExpected Initialize ( IRenderFeatureHost &InHost,
                                                        const TVector<FShaderProgramDesc> &InPrograms,
                                                        const FShaderCompilerConfig &InConfig = {} ) noexcept;

    /** @brief Returns the pipeline for one named program, if it was compiled successfully. */
    [[nodiscard]] TOptional<FRenderPipelineRef> FindPipeline ( FStringView InProgramName ) const noexcept;

    /** @brief Returns the shader for one named program and stage, if it was compiled successfully. */
    [[nodiscard]] TOptional<FRenderShaderRef> FindShader ( FStringView InProgramName, ERenderShaderStage InStage ) const noexcept;

    /** @brief Returns the compiled shader output for one named program and stage, if it was compiled successfully. */
    [[nodiscard]] TOptional<FShaderCompileOutputRef> FindCompiledShader ( FStringView InProgramName,
                                                                          ERenderShaderStage InStage ) const noexcept;
    /** @brief Returns the binding layout assembled for one named program. */
    [[nodiscard]] TOptional<FRenderBindingLayoutRef> FindBindingLayout ( FStringView InProgramName ) const noexcept;

    /**
     * @brief Returns the binding set created for one named program, if it declares sampler bindings.
     * @details A program without sampler bindings has no binding set: its pipeline layout declares
     *          none, and recording passes the empty optional instead.
     */
    [[nodiscard]] TOptional<FRenderBindingSetRef> FindBindingSet ( FStringView InProgramName ) const noexcept;

private:

    /** @brief Returns one named entry, or an empty value when the program is unknown. */
    [[nodiscard]] TOptional<const FProgramEntry *> FindProgram ( FStringView InProgramName ) const noexcept;

    TUniquePtr<FShaderProgramLibraryState> State;
};

} // namespace Lumen
