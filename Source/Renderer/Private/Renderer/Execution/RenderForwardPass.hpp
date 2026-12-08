/**
 * @file RenderForwardPass.hpp
 * @brief Built-in forward pass: pipeline, camera constants and visible proxy draws.
 */

#pragma once

#include <Maths/Matrix.hpp>
#include <Memory/Span.hpp>

#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Types/RHIShaderFormat.hpp>
#include <RHI/Types/RHIShaderStage.hpp>
#include <Renderer/Execution/RenderBarrierCache.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Templates/Expected.hpp>

namespace Lumen
{

class FRendererAssets;

namespace RHI
{

    class IRHIDevice;
    class IRHICommandList;
    class IRHIPipelineLayout;
    class IRHIShader;

} // namespace RHI

/**
 * @class FRenderForwardPass
 * @brief Records the whole forward pass over one target with cached barriers.
 */
class FRenderForwardPass final
{
public:

    /** @brief Creates the shaders, pipeline layout and graphics pipeline from the shader set. */
    [[nodiscard]] static TExpected<FRenderForwardPass, FRendererError> Create ( RHI::IRHIDevice &InDevice,
                                                                                const FRenderShaderSet &InShaders ) noexcept;

public:

    FRenderForwardPass ( const FRenderForwardPass & )           = delete;
    FRenderForwardPass &operator=( const FRenderForwardPass & ) = delete;
    FRenderForwardPass ( FRenderForwardPass && )                = default;
    FRenderForwardPass &operator=( FRenderForwardPass && )      = default;
    ~FRenderForwardPass ()                                      = default;

public:

    /** @brief Records barriers, the rendering scope and the visible proxies; returns the draw count. */
    [[nodiscard]] TExpected<UInt32, FRendererError>
    Record ( RHI::IRHICommandList &InCommandList, const FRenderFrameInput &InFrame, const FRendererAssets &InAssets ) noexcept;

private:

    explicit FRenderForwardPass ( TSharedRef<RHI::IRHIPipeline> InPipeline ) noexcept;

    /** @brief Maps a neutral shader format to the private RHI format. */
    [[nodiscard]] static RHI::ERHIShaderFormat ToRHIShaderFormat ( ERenderShaderFormat InFormat ) noexcept;

    /** @brief Creates one shader stage from the shader set bytecode and entry point. */
    [[nodiscard]] static TExpected<TSharedRef<RHI::IRHIShader>, FRendererError>
    CreateShader ( RHI::IRHIDevice &InDevice,
                   RHI::ERHIShaderStage InStage,
                   const FString &InEntryPoint,
                   const TSpan<const Byte> InBytecode,
                   const FRenderShaderSet &InShaders ) noexcept;

    /** @brief Creates the pipeline layout exposing the shared inline-constant range. */
    [[nodiscard]] static TExpected<TSharedRef<RHI::IRHIPipelineLayout>, FRendererError>
    CreatePipelineLayout ( RHI::IRHIDevice &InDevice, UInt32 InInlineConstantBytes ) noexcept;

    /** @brief Creates the fixed forward graphics pipeline over the created layout. */
    [[nodiscard]] static TExpected<TSharedRef<RHI::IRHIPipeline>, FRendererError>
    CreateGraphicsPipeline ( RHI::IRHIDevice &InDevice,
                             const TSharedRef<RHI::IRHIShader> &InVertexShader,
                             const TSharedRef<RHI::IRHIShader> &InPixelShader,
                             const TSharedRef<RHI::IRHIPipelineLayout> &InLayout ) noexcept;

    /** @brief Writes the active camera view/projection matrices as inline constants. */
    [[nodiscard]] static RHI::FRHIExpected WriteCameraInlineConstants ( const FRenderCameraRecord *InCamera,
                                                                        RHI::IRHICommandList &InCommandList ) noexcept;

    /** @brief Writes one proxy's world matrix over the third inline-constant slot. */
    [[nodiscard]] static RHI::FRHIExpected WriteWorldInlineConstants ( const Maths::FMat4x4f &InWorld,
                                                                       RHI::IRHICommandList &InCommandList ) noexcept;

    /** @brief Records the before-pass barriers, then opens the rendering scope with pipeline and camera constants bound. */
    [[nodiscard]] TExpected<void, FRendererError> BeginPass ( RHI::IRHICommandList &InCommandList,
                                                              const FRenderFrameInput &InFrame,
                                                              const FRenderBarrierCache::FPlan &InPlan ) noexcept;

    /** @brief Records draws for every visible proxy backed by a geometry asset; returns the draw count. */
    [[nodiscard]] TExpected<UInt32, FRendererError> RecordVisibleProxies ( RHI::IRHICommandList &InCommandList,
                                                                           const FRenderFrameInput &InFrame,
                                                                           const FRendererAssets &InAssets ) const noexcept;

    /** @brief Closes the rendering scope, then records the after-pass barriers. */
    [[nodiscard]] TExpected<void, FRendererError> EndPass ( RHI::IRHICommandList &InCommandList,
                                                            const FRenderBarrierCache::FPlan &InPlan ) const noexcept;

private:

    TSharedRef<RHI::IRHIPipeline> Pipeline;
    FRenderBarrierCache BarrierCache;
    /** @brief Reused rendering description; its attachment vector keeps its capacity. */
    RHI::FRHIRenderingDesc RenderingDesc{};
};

} // namespace Lumen
