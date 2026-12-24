/**
 * @file ShaderCompilerTypes.hpp
 * @brief Backend-neutral shader compilation values, diagnostics and results.
 */

#pragma once

#include <ShaderCompilerExport.hpp>

#include <Core/CoreTypes.hpp>
#include <Core/EnumFlags.hpp>

#include <Renderer/Execution/RenderFeature.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Map.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @enum EShaderLanguage
 * @brief Shader language of the source text.
 */
enum class EShaderLanguage : UInt8
{
    GLSL,
};

/**
 * @enum EShaderCompileFlags
 * @brief Compilation options controlling preprocessing and reflection.
 */
enum class EShaderCompileFlags : UInt8
{
    None             = 0U,
    LineDirectives   = 1U << 0U,
    StrictMode       = 1U << 1U,
    SkipCache        = 1U << 2U,
    KeepPreprocessed = 1U << 3U,
};

LUMEN_ENUM_FLAGS( EShaderCompileFlags );

/**
 * @enum EShaderIssueCode
 * @brief Structured shader compilation issue identifiers.
 */
enum class EShaderIssueCode : UInt8
{
    None,
    InvalidInput,
    SourceNotFound,
    IncludeNotFound,
    IncludeDepthExceeded,
    IncludeCycle,
    MissingBindingSlot,
    PreprocessorError,
    ReflectionFailed,
    BackendRejected,
    UnsupportedFormat,
    CacheCorrupted,
    InternalFailure,
};

/**
 * @enum EShaderDiagnosticSeverity
 * @brief Severity of a shader compilation diagnostic.
 */
enum class EShaderDiagnosticSeverity : UInt8
{
    Info,
    Warning,
    Error,
    Fatal,
};

/**
 * @struct FShaderDiagnostic
 * @brief One shader compilation diagnostic message.
 */
struct SHADERCOMPILER_EXPORT FShaderDiagnostic final
{
    EShaderIssueCode Code              = EShaderIssueCode::None;
    EShaderDiagnosticSeverity Severity = EShaderDiagnosticSeverity::Error;
    FString Message;
    FString SourceFile;
    UInt32 Line = 0U;
};

/**
 * @struct FShaderCompilerEnvironment
 * @brief Defines and virtual includes supplied by the client.
 */
struct SHADERCOMPILER_EXPORT FShaderCompilerEnvironment final
{
    TMap<FString, FString> Definitions;
    TMap<FString, FString> VirtualIncludes;

    FShaderCompilerEnvironment &SetDefine ( FStringView InName, FStringView InValue ) noexcept;
    [[nodiscard]] TOptional<FString> FindDefine ( FStringView InName ) const noexcept;
};

/**
 * @struct FShaderParameterAllocation
 * @brief std140 allocation of one reflected uniform-block member.
 */
struct SHADERCOMPILER_EXPORT FShaderParameterAllocation final
{
    FString Name;
    UInt32 BufferIndex = 0U;
    UInt32 Offset      = 0U;
    UInt32 Size        = 0U;
    FString TypeName;
};

/**
 * @class FShaderParameterMap
 * @brief Reflected uniform-block members keyed by name.
 */
class SHADERCOMPILER_EXPORT FShaderParameterMap final
{
public:

    Bool Add ( FStringView InName, const FShaderParameterAllocation &InAllocation ) noexcept;

public:

    [[nodiscard]] TOptional<FShaderParameterAllocation> Find ( FStringView InName ) const noexcept;
    [[nodiscard]] USize Size () const noexcept;
    [[nodiscard]] const TMap<FString, FShaderParameterAllocation> &GetAllocations () const noexcept;

private:

    TMap<FString, FShaderParameterAllocation> Allocations;
};

/**
 * @struct FShaderResourceBinding
 * @brief One reflected sampler binding.
 */
struct SHADERCOMPILER_EXPORT FShaderResourceBinding final
{
    UInt32 Slot = 0U;
    FString Name;
};

/**
 * @struct FShaderStorageBufferBinding
 * @brief One reflected storage buffer binding (`layout(std430, binding = N) ... buffer Name`).
 */
struct SHADERCOMPILER_EXPORT FShaderStorageBufferBinding final
{
    UInt32 Slot = 0U;
    FString Name;
    Bool bReadOnly = false;
};

/**
 * @struct FShaderStorageImageBinding
 * @brief One reflected storage image binding (`layout(binding = N, rgba8) uniform image2D Name`).
 */
struct SHADERCOMPILER_EXPORT FShaderStorageImageBinding final
{
    UInt32 Slot = 0U;
    FString Name;
    Bool bReadOnly = false;
};

/**
 * @struct FShaderUniformBlockBinding
 * @brief One reflected std140 uniform block declaration.
 */
struct SHADERCOMPILER_EXPORT FShaderUniformBlockBinding final
{
    UInt32 BufferIndex = 0U;
    TOptional<UInt32> Binding;
    FString Name;
    FString InstanceName;
    UInt32 ByteSize = 0U;
};

/**
 * @struct FShaderStageInterfaceAttribute
 * @brief One reflected `layout(location = N) in|out` stage-interface declaration.
 */
struct SHADERCOMPILER_EXPORT FShaderStageInterfaceAttribute final
{
    TOptional<UInt32> Location;
    FString TypeName;
    FString Name;
};

/**
 * @struct FShaderResourceTable
 * @brief Reflected samplers, storage buffers and images, uniform blocks and inline constant block identity and size.
 */
struct SHADERCOMPILER_EXPORT FShaderResourceTable final
{
    TVector<FShaderResourceBinding> Bindings;
    TVector<FShaderStorageBufferBinding> StorageBuffers;
    TVector<FShaderStorageImageBinding> StorageImages;
    TVector<FShaderUniformBlockBinding> UniformBlocks;
    UInt32 InlineConstantBytes = 0U;
    FString InlineBlockName;
    FString InlineBlockInstance;
    TOptional<UInt32> InlineBlockBinding;
    UInt32 InlineBlockBufferIndex = 0U;
};

/**
 * @struct FShaderSourceFile
 * @brief One loaded shader file with the resolved path used to find it.
 */
struct SHADERCOMPILER_EXPORT FShaderSourceFile final
{
    FString ResolvedPath;
    FString Text;
};

/**
 * @struct FShaderCompileStats
 * @brief Aggregated compilation statistics.
 */
struct SHADERCOMPILER_EXPORT FShaderCompileStats final
{
    Float64 PreprocessSeconds = 0.0;
    Float64 TranslateSeconds  = 0.0;
    USize SourceBytes         = 0U;
    USize OutputBytes         = 0U;
    USize CacheHits           = 0U;
    USize CacheMisses         = 0U;
};

/**
 * @struct FShaderCompileError
 * @brief Structured shader compilation failure.
 */
struct SHADERCOMPILER_EXPORT FShaderCompileError final
{
    EShaderIssueCode Code = EShaderIssueCode::InternalFailure;
    FString Message;
    TVector<FShaderDiagnostic> Diagnostics;
};

/**
 * @brief Converts a compile failure into the neutral Renderer extension error.
 */
SHADERCOMPILER_EXPORT FRenderExtensionError ConvertError ( Internal::TErrorTag<FRenderExtensionError>,
                                                           FShaderCompileError &&InError ) noexcept;

/**
 * @struct FShaderCompileInput
 * @brief One shader compilation request; filesystems are supplied by the compiler configuration.
 */
struct SHADERCOMPILER_EXPORT FShaderCompileInput final
{
    FString VirtualSourceFile;
    EShaderLanguage Language        = EShaderLanguage::GLSL;
    ERenderShaderStage Stage        = ERenderShaderStage::Pixel;
    FString EntryPoint              = "main";
    FString InlineConstantBlockName = "LumenForward";
    EShaderCompileFlags Flags       = EShaderCompileFlags::LineDirectives;
    FShaderCompilerEnvironment Environment;
    TVector<FString> IncludeDirectories;
};

/**
 * @struct FShaderPreprocessOutput
 * @brief Preprocessed source, include map and line-directive table.
 */
struct SHADERCOMPILER_EXPORT FShaderPreprocessOutput final
{
    FString Source;
    TMap<FString, FString> IncludeMap;
    TMap<UInt32, FString> SourceStringTable;
    TVector<FString> Dependencies;
    TVector<FShaderDiagnostic> Diagnostics;
};

/**
 * @struct FShaderCompileOutput
 * @brief Immutable result of one shader compilation.
 */
struct SHADERCOMPILER_EXPORT FShaderCompileOutput final
{
    TVector<Byte> Code;
    ERenderShaderFormat Format = ERenderShaderFormat::Source;
    ERenderShaderStage Stage   = ERenderShaderStage::Pixel;
    FString EntryPoint;
    /** Role the source declares with `#pragma lumen_kernel <Name>`; empty when it declares none. */
    FString KernelName;
    /** Programs the source declares a stage of with `#pragma lumen_program <Name>`, one line each. */
    TVector<FString> ProgramNames;
    FShaderParameterMap ParameterMap;
    FShaderResourceTable ResourceTable;
    TVector<FShaderStageInterfaceAttribute> Inputs;
    TVector<FShaderStageInterfaceAttribute> Outputs;
    Bool bHasEntryPoint = false;
    TVector<FShaderDiagnostic> Diagnostics;
    UInt64 ContentHash = 0ULL;
    TVector<FString> Dependencies;
    TOptional<FShaderPreprocessOutput> Preprocessed;
    FShaderCompileStats Stats;
};

using FShaderCompileOutputRef   = TSharedPtr<const FShaderCompileOutput>;
using FShaderCompileResult      = TExpected<FShaderCompileOutputRef, FShaderCompileError>;
using FShaderCompileOwnedResult = TExpected<FShaderCompileOutput, FShaderCompileError>;
using FShaderCompileStatus      = TExpected<void, FShaderCompileError>;
using FShaderFileResult         = TExpected<FShaderSourceFile, FShaderCompileError>;
using FShaderPreprocessResult   = TExpected<FShaderPreprocessOutput, FShaderCompileError>;

[[nodiscard]] SHADERCOMPILER_EXPORT FShaderCompileError MakeShaderError ( EShaderIssueCode InCode,
                                                                          FStringView InMessage ) noexcept;

[[nodiscard]] SHADERCOMPILER_EXPORT FShaderCompileError MakeShaderError ( EShaderIssueCode InCode,
                                                                          FStringView InPrefix,
                                                                          FStringView InSubject ) noexcept;

[[nodiscard]] SHADERCOMPILER_EXPORT FShaderDiagnostic MakeShaderDiagnostic ( EShaderDiagnosticSeverity InSeverity,
                                                                             EShaderIssueCode InCode,
                                                                             FStringView InMessage,
                                                                             FStringView InFile,
                                                                             UInt32 InLine ) noexcept;

} // namespace Lumen

#include "Inline/ShaderCompilerTypes.inl"
