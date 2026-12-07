/**
 * @file RenderGraphTransitionBuilder.hpp
 * @brief Barrier emission stage: tracks per-resource state and queue across the execution order.
 */

#pragma once

#include <Renderer/Graph/RenderGraphTypes.hpp>

namespace Lumen
{

class FRenderGraph;

/**
 * @class FTransitionBuilder
 * @brief Emits state and queue transitions wherever consecutive accesses disagree with the barrier state.
 * @details Imported resources also materialize their validated RHI transition; emitted barriers
 *          are sorted by segment, then by record position, for recording.
 */
class FTransitionBuilder final
{
public:

    explicit FTransitionBuilder ( FRenderGraph &InGraph ) noexcept;

    [[nodiscard]] FRenderExpected Build () noexcept;

private:

    struct FRecordDecision final
    {
        UInt32 PassOrdinal      = InvalidRenderPassOrdinal;
        Bool bBeforeDestination = false;
    };

    void InitializeBarrierStates () noexcept;
    [[nodiscard]] FRenderExpected EmitPassTransitions () noexcept;
    [[nodiscard]] FRenderExpected EmitAccessTransitions ( const FRenderPass &InPass ) noexcept;
    [[nodiscard]] FRenderExpected ProcessAccess ( const FRenderPass &InPass, const FRenderResourceAccess &InAccess ) noexcept;
    void AdvanceBarrierState ( const FRenderPass &InPass, const FRenderResourceAccess &InAccess ) noexcept;
    [[nodiscard]] FRenderExpected EmitFinalTransitions () noexcept;
    void SortTransitions () noexcept;
    [[nodiscard]] static Bool CompareTransitions ( const FRenderGraph &InGraph,
                                                   const FRenderTransition &InLeft,
                                                   const FRenderTransition &InRight ) noexcept;

    [[nodiscard]] FRenderExpected Emit ( FRenderResource &InOutResource,
                                         RHI::ERHIResourceState InBefore,
                                         RHI::ERHIResourceState InAfter,
                                         RHI::ERHIQueueType InSourceQueue,
                                         RHI::ERHIQueueType InDestinationQueue,
                                         UInt32 InSourcePass,
                                         UInt32 InDestinationPass ) noexcept;
    [[nodiscard]] static FRenderExpected ValidateTransition ( RHI::ERHIResourceState InBefore,
                                                              RHI::ERHIResourceState InAfter,
                                                              RHI::ERHIQueueType InSourceQueue,
                                                              RHI::ERHIQueueType InDestinationQueue,
                                                              UInt32 InResourceIndex,
                                                              UInt32 InSourcePass,
                                                              UInt32 InDestinationPass ) noexcept;
    [[nodiscard]] static FRecordDecision ResolveRecordPass ( RHI::ERHIQueueType InSourceQueue,
                                                             RHI::ERHIQueueType InDestinationQueue,
                                                             UInt32 InSourcePass,
                                                             UInt32 InDestinationPass ) noexcept;
    [[nodiscard]] FRenderTransition MakeTransitionRecord ( const FRenderResource &InResource,
                                                           RHI::ERHIResourceState InBefore,
                                                           RHI::ERHIResourceState InAfter,
                                                           RHI::ERHIQueueType InSourceQueue,
                                                           RHI::ERHIQueueType InDestinationQueue,
                                                           UInt32 InSourcePass,
                                                           UInt32 InDestinationPass,
                                                           const FRecordDecision &InDecision ) const noexcept;
    [[nodiscard]] static FRenderExpected BindImportedTransition ( FRenderTransition &InOutTransition,
                                                                  const FRenderResource &InResource,
                                                                  RHI::ERHIResourceState InBefore,
                                                                  RHI::ERHIResourceState InAfter,
                                                                  RHI::ERHIQueueType InSourceQueue,
                                                                  RHI::ERHIQueueType InDestinationQueue,
                                                                  UInt32 InRecordPass ) noexcept;

    FRenderGraph &Graph;
};

} // namespace Lumen
