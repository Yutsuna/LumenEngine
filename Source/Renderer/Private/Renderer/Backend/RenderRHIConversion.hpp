/**
 * @file RenderRHIConversion.hpp
 * @brief The one translation of the neutral renderer values to their RHI counterparts.
 * @details Every conversion is exact: a value the RHI does not know is an error naming its type, never a default.
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderPipelineState.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Templates/Expected.hpp>

#include <RHI/Bindings/RHIBindingLayoutDesc.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Pipelines/RHIBlendState.hpp>
#include <RHI/Pipelines/RHIDepthStencilState.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPrimitiveTopology.hpp>
#include <RHI/Pipelines/RHIRasterizerState.hpp>
#include <RHI/Pipelines/RHIVertexLayout.hpp>
#include <RHI/Resources/RHIResourceUsage.hpp>
#include <RHI/Resources/RHISamplerDesc.hpp>
#include <RHI/Shaders/IRHIShader.hpp>
#include <RHI/Types/RHIError.hpp>
#include <RHI/Types/RHIFormat.hpp>
#include <RHI/Types/RHIResourceState.hpp>
#include <RHI/Types/RHIShaderFormat.hpp>
#include <RHI/Types/RHIShaderStage.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;

} // namespace RHI

/** @brief Result of a conversion; an unknown value is an InvalidArgument error. */
template <typename TType> using TRHIConversion = TExpected<TType, RHI::FRHIError>;

/** @brief ERenderFormat::Unknown is an error: it names no format. */
[[nodiscard]] TRHIConversion<RHI::ERHIFormat> ToRHI ( ERenderFormat InFormat ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIShaderFormat> ToRHI ( ERenderShaderFormat InFormat ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIShaderStage> ToRHI ( ERenderShaderStage InStage ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIShaderBindingKind> ToRHI ( ERenderShaderBindingKind InKind ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIBindingType> ToRHI ( ERenderBindingType InType ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIResourceState> ToRHI ( ERenderResourceState InState ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIRenderingLoadOp> ToRHI ( ERenderLoadOp InLoadOp ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIRenderingStoreOp> ToRHI ( ERenderStoreOp InStoreOp ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHISamplerFilter> ToRHI ( ERenderFilter InFilter ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHISamplerAddressMode> ToRHI ( ERenderAddressMode InMode ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHICompareFunction> ToRHI ( ERenderCompareFunction InFunction ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIPrimitiveTopology> ToRHI ( ERenderPrimitiveTopology InTopology ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIFillMode> ToRHI ( ERenderFillMode InFill ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHICullMode> ToRHI ( ERenderCullMode InCull ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIFrontFace> ToRHI ( ERenderFrontFace InFrontFace ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIBlendFactor> ToRHI ( ERenderBlendFactor InFactor ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIBlendOp> ToRHI ( ERenderBlendOp InOp ) noexcept;
[[nodiscard]] TRHIConversion<RHI::ERHIVertexInputRate> ToRHI ( ERenderVertexInputRate InRate ) noexcept;

/** @brief The usages of a buffer holding vertices, indices or both; None is an error: nothing could read the buffer. */
[[nodiscard]] TRHIConversion<RHI::ERHIResourceUsage> ToRHI ( ERenderBufferUsage InUsage ) noexcept;

[[nodiscard]] TRHIConversion<RHI::FRHISamplerDesc> ToRHI ( const FRenderSamplerDesc &InDesc ) noexcept;
[[nodiscard]] TRHIConversion<RHI::FRHIRasterizerState> ToRHI ( const FRenderRasterizerState &InState ) noexcept;
[[nodiscard]] TRHIConversion<RHI::FRHIBlendAttachmentState> ToRHI ( const FRenderBlendState &InState ) noexcept;

/** @brief The tests of a depth state, whose format belongs to the pipeline; tests that cannot apply are an error. */
[[nodiscard]] TRHIConversion<RHI::FRHIDepthStencilState> ToRHI ( const FRenderDepthState &InState ) noexcept;

/** @brief Slot of the vertex buffer that feeds the attributes of one rate. */
[[nodiscard]] TRHIConversion<UInt32> GetVertexBufferSlot ( ERenderVertexInputRate InRate ) noexcept;

/** @brief Everything a pipeline description states by value; the caller adds the shaders and the layout. */
[[nodiscard]] TRHIConversion<RHI::FRHIGraphicsPipelineDesc>
MakeRHIPipelineState ( const FRenderGraphicsPipelineDesc &InDesc ) noexcept;

/** @brief Creates one shader stage. Its bytecode is read during the call only. */
[[nodiscard]] TRHIConversion<TSharedRef<RHI::IRHIShader>> CreateRHIShader ( RHI::IRHIDevice &InDevice,
                                                                            const FRenderShaderDesc &InDesc ) noexcept;

/**
 * @struct FRHIGraphicsStages
 * @brief The two stages of a graphics program.
 */
struct FRHIGraphicsStages final
{
    TSharedRef<RHI::IRHIShader> Vertex;
    TSharedRef<RHI::IRHIShader> Pixel;
};

/** @brief Creates both stages of a compiled program. */
[[nodiscard]] TRHIConversion<FRHIGraphicsStages> CreateRHIGraphicsStages ( RHI::IRHIDevice &InDevice,
                                                                           const FRenderShaderSet &InShaders ) noexcept;

/**
 * @brief Checks that a device runs compiled programs before any object is created from them.
 * @param InSubject What the programs belong to, named by the error.
 * @return Unsupported when the device lacks the shader format or cannot hold that many bytes of inline constants.
 */
[[nodiscard]] TRHIConversion<void> CheckShaderSupport ( const RHI::IRHIDevice &InDevice,
                                                        ERenderShaderFormat InFormat,
                                                        USize InInlineConstantBytes,
                                                        FStringView InSubject ) noexcept;

} // namespace Lumen
