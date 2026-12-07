/**
 * @file RenderGraphTransitionBuilder.cpp
 * @brief Implements barrier tracking and transition emission.
 */

#include <Renderer/Graph/RenderGraphTransitionBuilder.hpp>

#include <Renderer/Graph/RenderGraph.hpp>
#include <Renderer/Graph/RenderGraphCompileError.hpp>
#include <Renderer/Graph/RenderGraphTransition.hpp>

#include <Algo/Sort.hpp>

/**
 * Public
 */

Lumen::FTransitionBuilder::FTransitionBuilder ( FRenderGraph &InGraph ) noexcept : Graph( InGraph )
{
}

Lumen::FRenderExpected Lumen::FTransitionBuilder::Build () noexcept
{
    InitializeBarrierStates();
    LUMEN_TRY_EXPECT_ERROR( EmitPassTransitions() );
    LUMEN_TRY_EXPECT_ERROR( EmitFinalTransitions() );
    SortTransitions();
    return {};
}

/**
 * Private
 */

void Lumen::FTransitionBuilder::InitializeBarrierStates () noexcept
{
    Graph.Transitions.clear();
    for ( USize ResourceIndex = 0U; ResourceIndex < Graph.Resources.size(); ++ResourceIndex )
    {
        const FRenderResource &Resource = Graph.Resources.at( ResourceIndex );
        auto &State                     = Graph.ResourceStates.at( ResourceIndex );
        State.LastBarrierPass           = InvalidRenderPassOrdinal;
        State.BarrierState              = Resource.bImported ? Resource.Binding.InitialState : RHI::ERHIResourceState::Undefined;
        State.BarrierQueue              = Resource.bImported ? Resource.Binding.InitialQueue : RHI::ERHIQueueType::Graphics;
        State.bBarrierInitialized       = Resource.bImported;
    }
}

Lumen::FRenderExpected Lumen::FTransitionBuilder::EmitPassTransitions () noexcept
{
    for ( const UInt32 Ordinal : Graph.ExecutionOrder )
    {
        LUMEN_TRY_EXPECT_ERROR( EmitAccessTransitions( Graph.Passes.at( Ordinal ) ) );
    }
    return {};
}

Lumen::FRenderExpected Lumen::FTransitionBuilder::EmitAccessTransitions ( const FRenderPass &InPass ) noexcept
{
    for ( const FRenderResourceAccess &Access : InPass.Reads )
    {
        LUMEN_TRY_EXPECT_ERROR( ProcessAccess( InPass, Access ) );
    }
    for ( const FRenderResourceAccess &Access : InPass.Writes )
    {
        LUMEN_TRY_EXPECT_ERROR( ProcessAccess( InPass, Access ) );
    }
    return {};
}

Lumen::FRenderExpected Lumen::FTransitionBuilder::ProcessAccess ( const FRenderPass &InPass,
                                                                  const FRenderResourceAccess &InAccess ) noexcept
{
    FRenderResource &Resource            = Graph.Resources.at( InAccess.Resource.Index );
    auto &State                          = Graph.ResourceStates.at( InAccess.Resource.Index );
    const RHI::ERHIResourceState Before  = State.bBarrierInitialized ? State.BarrierState : RHI::ERHIResourceState::Undefined;
    const RHI::ERHIQueueType SourceQueue = State.bBarrierInitialized ? State.BarrierQueue : InPass.Desc.Queue;
    const UInt32 SourcePass              = State.LastBarrierPass;

    /** INFO: An initial queue change is legal only with a state change, which the RHI barrier can represent. */
    if ( Resource.bImported and SourcePass == InvalidRenderPassOrdinal and SourceQueue != InPass.Desc.Queue and
         Before == InAccess.State )
    {
        return MakeCompileError( ERenderErrorCode::InvalidInitialQueue, InPass.Ordinal, InAccess.Resource.Index );
    }
    if ( Before != InAccess.State or SourceQueue != InPass.Desc.Queue )
    {
        LUMEN_TRY_EXPECT_ERROR(
            Emit( Resource, Before, InAccess.State, SourceQueue, InPass.Desc.Queue, SourcePass, InPass.Ordinal ) );
    }
    AdvanceBarrierState( InPass, InAccess );
    return {};
}

void Lumen::FTransitionBuilder::AdvanceBarrierState ( const FRenderPass &InPass, const FRenderResourceAccess &InAccess ) noexcept
{
    auto &State               = Graph.ResourceStates.at( InAccess.Resource.Index );
    State.BarrierState        = InAccess.State;
    State.BarrierQueue        = InPass.Desc.Queue;
    State.LastBarrierPass     = InPass.Ordinal;
    State.bBarrierInitialized = true;
}

Lumen::FRenderExpected Lumen::FTransitionBuilder::EmitFinalTransitions () noexcept
{
    for ( FRenderResource &Resource : Graph.Resources )
    {
        if ( not Resource.bImported or not Resource.bActive )
        {
            continue;
        }
        const auto &State = Graph.ResourceStates.at( Resource.Handle.Index );
        if ( State.BarrierState != Resource.Binding.FinalState or State.BarrierQueue != Resource.Binding.FinalQueue )
        {
            LUMEN_TRY_EXPECT_ERROR( Emit( Resource, State.BarrierState, Resource.Binding.FinalState, State.BarrierQueue,
                                          Resource.Binding.FinalQueue, State.LastBarrierPass, InvalidRenderPassOrdinal ) );
        }
    }
    return {};
}

void Lumen::FTransitionBuilder::SortTransitions () noexcept
{
    Algo::Sort( Graph.Transitions, [this] ( const FRenderTransition &InLeft, const FRenderTransition &InRight ) noexcept
    {
        return CompareTransitions( Graph, InLeft, InRight );
    } );
}

/** @brief Orders transitions by segment, record position, record point, then resource and destination. */
Lumen::Bool Lumen::FTransitionBuilder::CompareTransitions ( const FRenderGraph &InGraph,
                                                            const FRenderTransition &InLeft,
                                                            const FRenderTransition &InRight ) noexcept
{
    if ( InLeft.SegmentIndex != InRight.SegmentIndex )
    {
        return InLeft.SegmentIndex < InRight.SegmentIndex;
    }
    const UInt32 LeftPosition  = InGraph.Passes.at( InLeft.RecordPassOrdinal ).TopologicalPosition;
    const UInt32 RightPosition = InGraph.Passes.at( InRight.RecordPassOrdinal ).TopologicalPosition;
    if ( LeftPosition != RightPosition )
    {
        return LeftPosition < RightPosition;
    }
    if ( InLeft.RecordPoint != InRight.RecordPoint )
    {
        return InLeft.RecordPoint == ERenderTransitionRecordPoint::BeforePass;
    }
    if ( InLeft.Resource.Index != InRight.Resource.Index )
    {
        return InLeft.Resource.Index < InRight.Resource.Index;
    }
    return InLeft.DestinationPassOrdinal < InRight.DestinationPassOrdinal;
}

Lumen::FRenderExpected Lumen::FTransitionBuilder::Emit ( FRenderResource &InOutResource,
                                                         const RHI::ERHIResourceState InBefore,
                                                         const RHI::ERHIResourceState InAfter,
                                                         const RHI::ERHIQueueType InSourceQueue,
                                                         const RHI::ERHIQueueType InDestinationQueue,
                                                         const UInt32 InSourcePass,
                                                         const UInt32 InDestinationPass ) noexcept
{
    const UInt32 ResourceIndex = InOutResource.Handle.Index;
    LUMEN_TRY_EXPECT_ERROR( ValidateTransition( InBefore, InAfter, InSourceQueue, InDestinationQueue, ResourceIndex, InSourcePass,
                                                InDestinationPass ) );

    const FRecordDecision Decision = ResolveRecordPass( InSourceQueue, InDestinationQueue, InSourcePass, InDestinationPass );
    if ( Decision.PassOrdinal == InvalidRenderPassOrdinal or Decision.PassOrdinal >= Graph.Passes.size() )
    {
        return MakeCompileError( ERenderErrorCode::InvalidInitialQueue, InDestinationPass, ResourceIndex, InSourcePass );
    }
    if ( Graph.Transitions.size() >= Graph.Capacities.TransitionCount )
    {
        return MakeCompileError( ERenderErrorCode::CapacityExceeded, Decision.PassOrdinal, ResourceIndex );
    }

    FRenderTransition Transition = MakeTransitionRecord( InOutResource, InBefore, InAfter, InSourceQueue, InDestinationQueue,
                                                         InSourcePass, InDestinationPass, Decision );
    if ( Transition.SegmentIndex == InvalidRenderQueueSegmentIndex )
    {
        return MakeCompileError( ERenderErrorCode::InvalidTransition, Decision.PassOrdinal, ResourceIndex );
    }
    LUMEN_TRY_EXPECT_ERROR( BindImportedTransition( Transition, InOutResource, InBefore, InAfter, InSourceQueue,
                                                    InDestinationQueue, Decision.PassOrdinal ) );
    Graph.Transitions.push_back( std::move( Transition ) );
    return {};
}

Lumen::FRenderExpected Lumen::FTransitionBuilder::ValidateTransition ( const RHI::ERHIResourceState InBefore,
                                                                       const RHI::ERHIResourceState InAfter,
                                                                       const RHI::ERHIQueueType InSourceQueue,
                                                                       const RHI::ERHIQueueType InDestinationQueue,
                                                                       const UInt32 InResourceIndex,
                                                                       const UInt32 InSourcePass,
                                                                       const UInt32 InDestinationPass ) noexcept
{
    if ( InSourceQueue != InDestinationQueue and InBefore == InAfter )
    {
        return MakeCompileError( ERenderErrorCode::UnsupportedQueueTransfer, InDestinationPass, InResourceIndex, InSourcePass );
    }
    if ( InAfter == RHI::ERHIResourceState::Undefined or not RHI::IsValidRHIResourceTransition( InBefore, InAfter ) )
    {
        return MakeCompileError( ERenderErrorCode::InvalidTransition, InDestinationPass, InResourceIndex, InSourcePass );
    }
    return {};
}

Lumen::FTransitionBuilder::FRecordDecision
Lumen::FTransitionBuilder::ResolveRecordPass ( const RHI::ERHIQueueType InSourceQueue,
                                               const RHI::ERHIQueueType InDestinationQueue,
                                               const UInt32 InSourcePass,
                                               const UInt32 InDestinationPass ) noexcept
{
    /**
     * INFO: A first access to an imported resource has no source pass to record into; its acquire barrier belongs in the
     *       destination command list even when the queue changes.
     */
    const Bool bBeforeDestination = InDestinationPass != InvalidRenderPassOrdinal and
                                    ( InSourceQueue == InDestinationQueue or InSourcePass == InvalidRenderPassOrdinal );
    return FRecordDecision{ .PassOrdinal        = bBeforeDestination ? InDestinationPass : InSourcePass,
                            .bBeforeDestination = bBeforeDestination };
}

Lumen::FRenderTransition Lumen::FTransitionBuilder::MakeTransitionRecord ( const FRenderResource &InResource,
                                                                           const RHI::ERHIResourceState InBefore,
                                                                           const RHI::ERHIResourceState InAfter,
                                                                           const RHI::ERHIQueueType InSourceQueue,
                                                                           const RHI::ERHIQueueType InDestinationQueue,
                                                                           const UInt32 InSourcePass,
                                                                           const UInt32 InDestinationPass,
                                                                           const FRecordDecision &InDecision ) const noexcept
{
    FRenderTransition Transition;
    Transition.Resource               = InResource.Handle;
    Transition.Range                  = InResource.Range;
    Transition.Before                 = InBefore;
    Transition.After                  = InAfter;
    Transition.SourceQueue            = InSourceQueue;
    Transition.DestinationQueue       = InDestinationQueue;
    Transition.SourcePassOrdinal      = InSourcePass;
    Transition.DestinationPassOrdinal = InDestinationPass;
    Transition.RecordPassOrdinal      = InDecision.PassOrdinal;
    Transition.RecordPoint =
        InDecision.bBeforeDestination ? ERenderTransitionRecordPoint::BeforePass : ERenderTransitionRecordPoint::AfterPass;
    Transition.SegmentIndex = Graph.PassSegmentIndices.at( InDecision.PassOrdinal );
    return Transition;
}

Lumen::FRenderExpected Lumen::FTransitionBuilder::BindImportedTransition ( FRenderTransition &InOutTransition,
                                                                           const FRenderResource &InResource,
                                                                           const RHI::ERHIResourceState InBefore,
                                                                           const RHI::ERHIResourceState InAfter,
                                                                           const RHI::ERHIQueueType InSourceQueue,
                                                                           const RHI::ERHIQueueType InDestinationQueue,
                                                                           const UInt32 InRecordPass ) noexcept
{
    if ( not InResource.bImported )
    {
        return {};
    }
    TExpected<RHI::FRHITransition, FRenderError> RHITransition =
        MakeBoundTransition( InResource.Handle, InResource.Desc, InResource.Binding, InResource.Range, InBefore, InAfter,
                             InSourceQueue, InDestinationQueue, ERenderErrorCode::InvalidTransition );
    if ( not RHITransition ) [[unlikely]]
    {
        return MakeCompileError( ERenderErrorCode::InvalidTransition, InRecordPass, InResource.Handle.Index );
    }
    InOutTransition.RHITransition.Emplace( std::move( *RHITransition ) );
    return {};
}
