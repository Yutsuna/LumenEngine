/**
 * @file ShaderReflection.hpp
 * @brief GLSL binding and std140 uniform-block reflection.
 */

#pragma once

#include <ShaderCompiler/Parser/ShaderLineMap.hpp>
#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

template <class TObject> using FShaderReflectionExpected = TExpected<TObject, FShaderCompileError>;

/**
 * @class FShaderReflectionParser
 * @brief GLSL binding, stage-interface and std140 uniform-block reflection parser.
 */
class FShaderReflectionParser final
{
public:

    [[nodiscard]] static FShaderCompileStatus Parse ( FStringView InSource,
                                                      const FShaderPreprocessOutput &InPreprocessed,
                                                      ERenderShaderStage InStage,
                                                      EShaderCompileFlags InFlags,
                                                      FShaderParameterMap &OutParameters,
                                                      FShaderResourceTable &OutResources,
                                                      TVector<FShaderStageInterfaceAttribute> &OutInputs,
                                                      TVector<FShaderStageInterfaceAttribute> &OutOutputs,
                                                      Bool &OutHasEntryPoint,
                                                      TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept;

private:

    /**
     * @struct FScanState
     * @brief Cursor and output-line bookkeeping shared by the scan and reflection passes.
     */
    struct FScanState
    {
        USize Cursor       = 0U;
        USize LineCursor   = 0U;
        UInt32 OutputLine  = 1U;
        UInt32 BufferIndex = 0U;
    };

    /**
     * @enum ELayoutKind
     * @brief Storage qualifier following a layout qualifier list.
     */
    enum class ELayoutKind : UInt8
    {
        Uniform,
        Input,
        Output,
    };

    /**
     * @struct FLayoutDeclaration
     * @brief One validated layout-qualified declaration found by the scanner.
     */
    struct FLayoutDeclaration
    {
        USize Position = 0U;                     /**< Position of the "layout" keyword in the sanitized source. */
        USize Offset   = 0U;                     /**< Scanner offset past the reflected type name. */
        FStringView Type;                        /**< Reflected GLSL type name. */
        TOptional<UInt32> Slot;                  /**< Parsed binding slot, if any. */
        TOptional<UInt32> Location;              /**< Parsed location slot, if any. */
        ELayoutKind Kind = ELayoutKind::Uniform; /**< Storage qualifier of the declaration. */
    };

    /**
     * @brief Builds the line map and warns when conditional directives are present.
     */
    [[nodiscard]] static FShaderLineMap BuildLineMap ( const FShaderPreprocessOutput &InPreprocessed,
                                                       TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept;

    /**
     * @brief Finds the next valid layout-qualified uniform declaration, skipping rejected candidates.
     * @return Nullopt when the scan is exhausted, or an error on malformed input.
     */
    [[nodiscard]] static FShaderReflectionExpected<TOptional<FLayoutDeclaration>>
    FindNextLayoutDeclaration ( FStringView InSource, FScanState &InOutState ) noexcept;

    /**
     * @brief Reflects a layout-qualified uniform block into the parameter map and resource table.
     */
    [[nodiscard]] static FShaderCompileStatus ReflectUniformBlock ( FStringView InSource,
                                                                    USize InBrace,
                                                                    const FLayoutDeclaration &InDeclaration,
                                                                    FScanState &InOutState,
                                                                    FShaderParameterMap &OutParameters,
                                                                    FShaderResourceTable &OutResources ) noexcept;

    /**
     * @brief Records one sampler binding, mapping the output line back through the line directives.
     */
    [[nodiscard]] static FShaderCompileStatus ReflectSampler ( FStringView InName,
                                                               const FLayoutDeclaration &InDeclaration,
                                                               FStringView InSource,
                                                               const FShaderLineMap &InLineMap,
                                                               EShaderCompileFlags InFlags,
                                                               FScanState &InOutState,
                                                               FShaderResourceTable &OutResources,
                                                               TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept;
};

} // namespace Lumen
