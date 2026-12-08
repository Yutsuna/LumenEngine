/**
 * @file RenderBarrierCache.hpp
 * @brief Resolved forward-pass barrier plans, cached per target texture.
 */

#pragma once

#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Graph/RenderGraphBuilder.hpp>
#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>

namespace Lumen
{

namespace RHI
{
    class IRHICommandList;
}

/**
 * @class FRenderBarrierCache
 * @brief Bounded round-robin cache of target-stable barrier plans (swapchain rotation).
 */
class FRenderBarrierCache final
{
public:

    /**
     * @struct FPlan
     * @brief Resolved barriers for one target texture, in recording order.
     */
    struct FPlan final
    {
        RHI::IRHITexture *TargetKey = nullptr;
        TArray<RHI::FRHITransition, 4U> Transitions{};
        TArray<ERenderTransitionRecordPoint, 4U> RecordPoints{};
        USize TransitionCount = 0ULL;
    };

    FRenderBarrierCache () noexcept;

public:

    /** @brief Returns the cached plan for the target, compiling it once on first use. */
    [[nodiscard]] TExpected<const FPlan *, FRendererError> GetOrResolve ( const TSharedRef<RHI::IRHITexture> &InTarget ) noexcept;

private:

    [[nodiscard]] const FPlan *Find ( RHI::IRHITexture *InKey ) const noexcept;
    [[nodiscard]] TExpected<const FPlan *, FRendererError> Resolve ( const TSharedRef<RHI::IRHITexture> &InTarget ) noexcept;

    [[nodiscard]] TExpected<FRenderResourceHandle, FRenderError>
    ImportTargetResource ( const TSharedRef<RHI::IRHITexture> &InTarget ) noexcept;

    [[nodiscard]] TExpected<FRenderPassHandle, FRenderError> DeclareTargetWritePass ( FRenderResourceHandle InResource ) noexcept;

    [[nodiscard]] TExpected<FCompiledRenderGraph, FRenderError> CompileBarrierGraph () noexcept;

    [[nodiscard]] TExpected<const FPlan *, FRendererError> StoreResolvedPlan ( const TSharedRef<RHI::IRHITexture> &InTarget,
                                                                               FCompiledRenderGraph &&InCompiled ) noexcept;

private:

    FRenderGraphBuilder GraphBuilder;
    TArray<FPlan, 4U> Plans{};
    USize NextSlot = 0ULL;
};

/** @brief Records the plan's barriers at one point relative to the pass. */
[[nodiscard]] TExpected<void, RHI::FRHIError> RecordBarriers ( const FRenderBarrierCache::FPlan &InPlan,
                                                               ERenderTransitionRecordPoint InPoint,
                                                               RHI::IRHICommandList &InCommandList ) noexcept;

} // namespace Lumen
