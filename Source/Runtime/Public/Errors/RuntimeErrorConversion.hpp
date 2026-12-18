/**
 * @file RuntimeErrorConversion.hpp
 * @brief Cross-layer `ConvertError` overloads into `FRuntimeError`, plus the terminal discard log.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <Actor/ActorLifecycle.hpp>
#include <Camera/OrbitController.hpp>
#include <Engine/EngineBusTopics.hpp>
#include <Errors/RuntimeError.hpp>
#include <Meta/Reflection.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Script/ScriptError.hpp>
#include <ShaderCompiler/ShaderCompilerTypes.hpp>
#include <String/String.hpp>
#include <String/StringView.hpp>
#include <World/WorldIngressJournal.hpp>
#include <World/WorldSpatialRegistry.hpp>

namespace Lumen
{

namespace Runtime
{

    /** @brief Converts a bus transport failure: both enumerators map to `WiringError` with distinct messages. */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               EBusError InError ) noexcept;

    /** @brief Converts an actor spawn failure; capacity enumerators map to `OutOfMemory`. */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               EActorSpawnError InError ) noexcept;

    /** @brief Converts a spatial registration failure. */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               ESpatialRegistryError InError ) noexcept;

    /** @brief Converts an orbit camera initialization failure. */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               EOrbitControllerError InError ) noexcept;

    /** @brief Converts a world ingress journal append failure (orbit pose/parameter publication). */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               EWorldIngressError InError ) noexcept;

    /** @brief Converts a renderer facade failure, moving its diagnostic message (rvalue source). */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               FRendererError &&InError ) noexcept;

    /** @brief Converts a renderer facade failure, copying its diagnostic message (lvalue source). */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               const FRendererError &InError ) noexcept;

    /**
     * @brief Converts a shader compilation failure.
     * @details Folds the located diagnostics through the shader compiler's own extension
     *          conversion, then carries the extension code name and message like a renderer
     *          facade failure.
     */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               Lumen::FShaderCompileError &&InError ) noexcept;

    /** @brief Converts a shader compilation failure, copying it (lvalue source). */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               const Lumen::FShaderCompileError &InError ) noexcept;

    /** @brief Identity conversion for service replies already carrying `FRuntimeError` (rvalue source). */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               FRuntimeError &&InError ) noexcept;

    /** @brief Identity conversion for service replies already carrying `FRuntimeError` (lvalue source). */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               const FRuntimeError &InError ) noexcept;

    /** @brief Converts an interactive failure, moving its message (rvalue source). */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               Script::FScriptError &&InError ) noexcept;

    /** @brief Converts an interactive failure, copying its message (lvalue source). */
    [[nodiscard]] FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                               const Script::FScriptError &InError ) noexcept;

    /** @brief Converts a Runtime failure answered to the console or a script (rvalue source). */
    [[nodiscard]] Script::FScriptError ConvertError ( Lumen::Internal::TErrorTag<Script::FScriptError> LUMEN_UNUSED InTag,
                                                      FRuntimeError &&InError ) noexcept;

    /** @brief Converts a Runtime failure answered to the console or a script (lvalue source). */
    [[nodiscard]] Script::FScriptError ConvertError ( Lumen::Internal::TErrorTag<Script::FScriptError> LUMEN_UNUSED InTag,
                                                      const FRuntimeError &InError ) noexcept;

    /**
     * @brief Describes a discarded error for `LUMEN_LOG_DISCARD`, without allocating: enumerator
     *        name for enums, a view of the carried `Message` for structured errors (their `Code`
     *        stays on the value when propagated instead), a placeholder otherwise. Formatting the
     *        view happens inside the logger, within its documented failure containment.
     */
    template <typename TErrorType> [[nodiscard]] FStringView DescribeDiscardedError ( const TErrorType &InError ) noexcept;

} // namespace Runtime

/**
 * @brief Converts a shader compilation failure into a renderer-facade failure.
 * @details Folds the located diagnostics through the shader compiler's extension conversion
 *          and carries the message under the stable `ShaderFailed` category. Declared in
 *          the `Lumen` namespace (the target error's namespace) so macro propagation finds
 *          it by ADL from any handler returning a renderer-facade result.
 */
[[nodiscard]] FRendererError ConvertError ( Lumen::Internal::TErrorTag<FRendererError> LUMEN_UNUSED InTag,
                                            Lumen::FShaderCompileError &&InError ) noexcept;

/** @brief Converts an authored mesh attachment failure into an interactive script error (ADL hook for LUMEN_TRY). */
[[nodiscard]] Script::FScriptError ConvertError ( Internal::TErrorTag<Script::FScriptError> LUMEN_UNUSED InTag,
                                                  EWorldRenderContentError InError ) noexcept;

/** @brief Converts a refused actor destruction into an interactive script error (ADL hook for LUMEN_TRY). */
[[nodiscard]] Script::FScriptError ConvertError ( Internal::TErrorTag<Script::FScriptError> LUMEN_UNUSED InTag,
                                                  EActorDestroyError InError ) noexcept;

} // namespace Lumen

/**
 * @brief Logs a discarded result exactly once at its terminal site (void handlers with no error channel).
 */
#define LUMEN_LOG_DISCARD( Category, Result, Context )                                                                           \
    do                                                                                                                           \
    {                                                                                                                            \
        decltype( ( Result ) ) &&LumenDiscardResultPriv = ( Result );                                                            \
        if ( not LumenDiscardResultPriv ) [[unlikely]]                                                                           \
        {                                                                                                                        \
            LUMEN_LOG_ERROR( Category, "{}: {}.", Context,                                                                       \
                             ::Lumen::Runtime::DescribeDiscardedError( LumenDiscardResultPriv.Error() ) );                       \
        }                                                                                                                        \
    } while ( false )

#include "Inline/RuntimeErrorConversion.inl"
