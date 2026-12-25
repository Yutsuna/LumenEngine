/**
 * @file ShaderReflection.hpp
 * @brief GLSL binding, storage-buffer, stage-interface and std140 uniform-block reflection.
 */

#pragma once

#include <ShaderCompiler/Parser/ShaderLineMap.hpp>
#include <ShaderCompiler/Parser/ShaderStd140.hpp>
#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

template <class TObject> using FShaderReflectionExpected = TExpected<TObject, FShaderCompileError>;

/**
 * @class FShaderReflectionParser
 * @brief GLSL binding, storage buffer and image, stage-interface and std140 uniform-block reflection parser.
 */
class FShaderReflectionParser final
{
public:

    /** @brief Names given by the lines of a source that open with InDirective, in order: `<InDirective> <Name>`. */
    [[nodiscard]] static TVector<FStringView> FindPragmaNames ( FStringView InSource, FStringView InDirective ) noexcept;

    [[nodiscard]] static FShaderCompileStatus Parse ( FStringView InSource,
                                                      const FShaderPreprocessOutput &InPreprocessed,
                                                      ERenderShaderStage InStage,
                                                      EShaderCompileFlags InFlags,
                                                      FShaderParameterMap &OutParameters,
                                                      FShaderResourceTable &OutResources,
                                                      TVector<FShaderStageInterfaceAttribute> &OutInputs,
                                                      TVector<FShaderStageInterfaceAttribute> &OutOutputs,
                                                      Bool &OutHasEntryPoint,
                                                      TVector<FShaderDiagnostic> &OutDiagnostics,
                                                      FStringView InInlineBlockName = "LumenForward" ) noexcept;

private:

    struct FScanState
    {
        USize Cursor       = 0U;
        USize LineCursor   = 0U;
        UInt32 OutputLine  = 1U;
        UInt32 BufferIndex = 0U;
    };

    enum class ELayoutKind : UInt8
    {
        Uniform,
        StorageBuffer,
        Input,
        Output,
    };

    struct FLayoutDeclaration
    {
        USize Position = 0U;
        USize Offset   = 0U;
        FStringView Type;
        TOptional<UInt32> Slot;
        TOptional<UInt32> Location;
        ELayoutKind Kind = ELayoutKind::Uniform;
        Bool bReadOnly   = false;
    };

    [[nodiscard]] static FShaderLineMap BuildLineMap ( const FShaderPreprocessOutput &InPreprocessed,
                                                       TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept;

    [[nodiscard]] static FShaderReflectionExpected<TOptional<FLayoutDeclaration>>
    FindNextLayoutDeclaration ( FStringView InSource, FScanState &InOutState ) noexcept;

    [[nodiscard]] static FShaderCompileStatus ReflectUniformBlock ( FStringView InSource,
                                                                    USize InBrace,
                                                                    const FLayoutDeclaration &InDeclaration,
                                                                    FStringView InInlineBlockName,
                                                                    const TMap<FString, FStd140Layout> &InStructs,
                                                                    FScanState &InOutState,
                                                                    FShaderParameterMap &OutParameters,
                                                                    FShaderResourceTable &OutResources ) noexcept;

    /** @brief Moves the line cursor to a declaration and returns where its author wrote it. */
    [[nodiscard]] static FShaderSourceLocation Locate ( FStringView InSource,
                                                        const FLayoutDeclaration &InDeclaration,
                                                        const FShaderLineMap &InLineMap,
                                                        FScanState &InOutState ) noexcept;

    [[nodiscard]] static FShaderCompileStatus ReflectStorageBuffer ( FStringView InSource,
                                                                     USize InBrace,
                                                                     const FLayoutDeclaration &InDeclaration,
                                                                     const FShaderLineMap &InLineMap,
                                                                     EShaderCompileFlags InFlags,
                                                                     FScanState &InOutState,
                                                                     FShaderResourceTable &OutResources,
                                                                     TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept;

    [[nodiscard]] static FShaderCompileStatus ReflectStorageImage ( FStringView InName,
                                                                    const FLayoutDeclaration &InDeclaration,
                                                                    FStringView InSource,
                                                                    const FShaderLineMap &InLineMap,
                                                                    EShaderCompileFlags InFlags,
                                                                    FScanState &InOutState,
                                                                    FShaderResourceTable &OutResources,
                                                                    TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept;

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
