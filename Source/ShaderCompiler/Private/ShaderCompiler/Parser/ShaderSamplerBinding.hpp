/**
 * @file ShaderSamplerBinding.hpp
 * @brief Records reflected sampler, storage-buffer and storage-image bindings and missing-slot diagnostics.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <ShaderCompiler/Parser/ShaderLineMap.hpp>
#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

/** @brief Records one sampler binding, or diagnoses its missing layout slot. */
[[nodiscard]] FShaderCompileStatus RecordShaderSamplerBinding ( FStringView InName,
                                                                TOptional<UInt32> InSlot,
                                                                const FShaderSourceLocation &InLocation,
                                                                EShaderCompileFlags InFlags,
                                                                FShaderResourceTable &OutResources,
                                                                TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept;

/** @brief Records one storage-buffer binding, or diagnoses its missing layout slot. */
[[nodiscard]] FShaderCompileStatus RecordShaderStorageBufferBinding ( FStringView InName,
                                                                      TOptional<UInt32> InSlot,
                                                                      Bool bInReadOnly,
                                                                      const FShaderSourceLocation &InLocation,
                                                                      EShaderCompileFlags InFlags,
                                                                      FShaderResourceTable &OutResources,
                                                                      TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept;

/** @brief Records one storage-image binding, or diagnoses its missing layout slot. */
[[nodiscard]] FShaderCompileStatus RecordShaderStorageImageBinding ( FStringView InName,
                                                                     TOptional<UInt32> InSlot,
                                                                     Bool bInReadOnly,
                                                                     const FShaderSourceLocation &InLocation,
                                                                     EShaderCompileFlags InFlags,
                                                                     FShaderResourceTable &OutResources,
                                                                     TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept;

} // namespace Lumen
