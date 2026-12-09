/**
 * @file RenderForwardPass.hpp
 * @brief Built-in forward pass: pipeline cache, camera constants and visible proxy draws.
 */

#pragma once

#include <Maths/Matrix.hpp>
#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>

#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/IRHIPipelineLayout.hpp>
#include <RHI/Pipelines/RHIRasterizerState.hpp>
#include <RHI/Shaders/IRHIShader.hpp>
#include <RHI/Types/RHIShaderFormat.hpp>
#include <RHI/Types/RHIShaderStage.hpp>
#include <Renderer/Execution/RenderBarrierCache.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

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
 * @details Pipelines are cached by (shared shader set identity, culling): the session
 *          default material is one pinned entry created eagerly at Create; material
 *          entries are created lazily on first use and evicted by EvictUnused when no
 *          registered material references their key any more. The cache therefore holds
 *          at most the distinct live (set, culling) pairs plus the pinned default.
 */
class FRenderForwardPass final
{
public:

    /** @brief Creates the pass and eagerly builds the pinned session-default pipeline. */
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
    [[nodiscard]] TExpected<UInt32, FRendererError> Record ( RHI::IRHICommandList &InCommandList,
                                                             RHI::IRHIDevice &InDevice,
                                                             const FRenderFrameInput &InFrame,
                                                             const FRendererAssets &InAssets ) noexcept;

    /** @brief Erases non-pinned cache entries no registered material references any more. Render thread only. */
    void EvictUnused ( const FRendererAssets &InAssets ) noexcept;

    /** @brief Number of cached pipelines (pinned default plus live material keys). */
    [[nodiscard]] USize GetPipelineCacheSize () const noexcept;

private:

    /**
     * @struct FForwardPipelineKey
     * @brief Cache identity of one pipeline: shared shader set identity plus authored culling.
     * @details The entry retains the shared set, so the identity pointer can never dangle
     *          while the entry lives.
     */
    struct FForwardPipelineKey final
    {
        const FRenderShaderSet *ShaderSet = nullptr;
        ERenderCullMode Cull              = ERenderCullMode::Back;

        friend bool operator==( const FForwardPipelineKey &, const FForwardPipelineKey & ) = default;
    };

    /**
     * @struct FForwardPipelineEntry
     * @brief One cached device pipeline with the shaders and layout it must outlive.
     */
    struct FForwardPipelineEntry final
    {
        FForwardPipelineKey Key;
        TSharedPtr<const FRenderShaderSet> ShaderSet;
        Bool bPinned = false;
        TSharedRef<RHI::IRHIShader> VertexShader;
        TSharedRef<RHI::IRHIShader> PixelShader;
        TSharedRef<RHI::IRHIPipelineLayout> Layout;
        TSharedRef<RHI::IRHIPipeline> Pipeline;
    };

    explicit FRenderForwardPass ( TSharedPtr<const FRenderShaderSet> InDefaultShaderSet ) noexcept;

    /** @brief Maps a neutral shader format to the private RHI format. */
    [[nodiscard]] static RHI::ERHIShaderFormat ToRHIShaderFormat ( ERenderShaderFormat InFormat ) noexcept;

    /** @brief Maps authored neutral culling to the private RHI rasterizer culling (exhaustive). */
    [[nodiscard]] static RHI::ERHICullMode ToRHICullMode ( ERenderCullMode InCull ) noexcept;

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

    /** @brief Creates the fixed forward graphics pipeline over the created layout with authored culling. */
    [[nodiscard]] static TExpected<TSharedRef<RHI::IRHIPipeline>, FRendererError>
    CreateGraphicsPipeline ( RHI::IRHIDevice &InDevice,
                             const TSharedRef<RHI::IRHIShader> &InVertexShader,
                             const TSharedRef<RHI::IRHIShader> &InPixelShader,
                             const TSharedRef<RHI::IRHIPipelineLayout> &InLayout,
                             ERenderCullMode InCull ) noexcept;

    /** @brief Returns the cached pipeline for (set, culling), creating shaders/layout/pipeline on a miss. */
    [[nodiscard]] TExpected<TSharedRef<RHI::IRHIPipeline>, FRendererError>
    GetOrCreatePipeline ( RHI::IRHIDevice &InDevice,
                          const TSharedPtr<const FRenderShaderSet> &InShaderSet,
                          ERenderCullMode InCull,
                          Bool bPinned ) noexcept;

    /** @brief Writes the active camera view/projection matrices as inline constants. */
    [[nodiscard]] static RHI::FRHIExpected WriteCameraInlineConstants ( const FRenderCameraRecord *InCamera,
                                                                        RHI::IRHICommandList &InCommandList ) noexcept;

    /** @brief Writes one proxy's world matrix over the third inline-constant slot. */
    [[nodiscard]] static RHI::FRHIExpected WriteWorldInlineConstants ( const Maths::FMat4x4f &InWorld,
                                                                       RHI::IRHICommandList &InCommandList ) noexcept;

    /** @brief Records the before-pass barriers, then opens the rendering scope and binds camera constants. */
    [[nodiscard]] TExpected<void, FRendererError> BeginPass ( RHI::IRHICommandList &InCommandList,
                                                              const FRenderFrameInput &InFrame,
                                                              const FRenderBarrierCache::FPlan &InPlan ) noexcept;

    /** @brief Records draws for every visible proxy backed by a geometry asset; returns the draw count. */
    [[nodiscard]] TExpected<UInt32, FRendererError> RecordVisibleProxies ( RHI::IRHICommandList &InCommandList,
                                                                           RHI::IRHIDevice &InDevice,
                                                                           const FRenderFrameInput &InFrame,
                                                                           const FRendererAssets &InAssets ) noexcept;

    /** @brief Closes the rendering scope, then records the after-pass barriers. */
    [[nodiscard]] TExpected<void, FRendererError> EndPass ( RHI::IRHICommandList &InCommandList,
                                                            const FRenderBarrierCache::FPlan &InPlan ) const noexcept;

private:

    /** @brief Session-default shader set (pinned pipeline key); materials resolve their own sets. */
    TSharedPtr<const FRenderShaderSet> DefaultShaderSet;
    TVector<FForwardPipelineEntry> PipelineCache;
    /** @brief Last missing-geometry diagnostic already logged (log-once signature). */
    TOptional<FRenderGeometryId> LastMissingGeometry;
    /** @brief Last material-fallback diagnostic already logged (log-once signature). */
    TOptional<FRenderMaterialId> LastFallbackMaterial;
    FRenderBarrierCache BarrierCache;
    /** @brief Reused rendering description; its attachment vector keeps its capacity. */
    RHI::FRHIRenderingDesc RenderingDesc{};
};

} // namespace Lumen
