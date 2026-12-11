/**
 * @file RenderErrorConversion.hpp
 * @brief Cross-layer `ConvertError` overloads for Renderer errors (ADL hooks for `LUMEN_EXPECT`).
 */

#pragma once

#include <Renderer/Execution/RenderExecutor.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RendererError.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Frame/RenderProxyTypes.hpp>
#include <Renderer/Graph/RenderGraphTypes.hpp>

#include <RHI/Types/RHIError.hpp>

#include <String/StringUtils.hpp>
#include <Thread/MPSCQueue.hpp>

namespace Lumen
{

[[nodiscard]] FRendererError ConvertError ( Internal::TErrorTag<FRendererError> InTag, RHI::FRHIError &&InError ) noexcept;

[[nodiscard]] FRendererError ConvertError ( Internal::TErrorTag<FRendererError> InTag, const RHI::FRHIError &InError ) noexcept;

[[nodiscard]] FRendererError ConvertError ( Internal::TErrorTag<FRendererError> InTag, const FRenderError &InError ) noexcept;

[[nodiscard]] FRendererError ConvertError ( Internal::TErrorTag<FRendererError> InTag, const ERenderProxyError InError ) noexcept;

[[nodiscard]] FRendererError ConvertError ( Internal::TErrorTag<FRendererError> InTag,
                                            const ERenderExecutorError InError ) noexcept;

[[nodiscard]] ERenderExecutorError ConvertError ( Internal::TErrorTag<ERenderExecutorError> InTag,
                                                  const Thread::EMPSCQueueError InError ) noexcept;

[[nodiscard]] FRenderExtensionError ConvertError ( Internal::TErrorTag<FRenderExtensionError> InTag,
                                                   RHI::FRHIError &&InError ) noexcept;

[[nodiscard]] FRenderExtensionError ConvertError ( Internal::TErrorTag<FRenderExtensionError> InTag,
                                                   const RHI::FRHIError &InError ) noexcept;

[[nodiscard]] FRenderExtensionError ConvertError ( Internal::TErrorTag<FRenderExtensionError> InTag,
                                                   const FRenderError &InError ) noexcept;

[[nodiscard]] FRendererError ConvertError ( Internal::TErrorTag<FRendererError> InTag, FRenderExtensionError &&InError ) noexcept;

[[nodiscard]] FRendererError ConvertError ( Internal::TErrorTag<FRendererError> InTag,
                                            const FRenderExtensionError &InError ) noexcept;

namespace Internal
{

    /** @brief Exhaustive `ERHIErrorCode` → facade category mapping. */
    [[nodiscard]] ERendererError MapRHIErrorCode ( const RHI::ERHIErrorCode InCode ) noexcept;

    /** @brief Appends the RHI condition/native code to a message so neither is lost in conversion. */
    void AppendRHIContext ( FString &InOutMessage, const RHI::FRHIError &InError ) noexcept;

    /** @brief Stable name of a render-graph error code, for composed diagnostics. */
    [[nodiscard]] const char *RenderErrorCodeName ( const ERenderErrorCode InCode ) noexcept;

    /** @brief Composes the diagnostic message carried by a converted `FRenderError`. */
    [[nodiscard]] FString RenderErrorMessage ( const FRenderError &InError ) noexcept;

    /** @brief Exhaustive `ERHIErrorCode` → extension-error category mapping (context-free default). */
    [[nodiscard]] ERenderExtensionErrorCode MapRHIToExtensionCode ( const RHI::ERHIErrorCode InCode ) noexcept;

} // namespace Internal

} // namespace Lumen

#include "Inline/RenderErrorConversion.inl"
