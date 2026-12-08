/**
 * @file RenderBarrierCache.cpp
 * @brief Implements per-target barrier plan resolution and recording.
 */

#include <RHI/Commands/IRHICommandList.hpp>

#include <Renderer/Execution/RenderBarrierCache.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Graph/CompiledRenderGraph.hpp>
#include <Renderer/Graph/RenderGraphContext.hpp>

#include <Algo/Find.hpp>

#include <utility>

/**
 * Public
 */

Lumen::FRenderBarrierCache::FRenderBarrierCache () noexcept
    : GraphBuilder(
          FRenderGraphCapacities{ .PassCount = 1U, .ResourceCount = 1U, .WriteCountPerPass = 1U, .TransitionCount = 4U } )
{
    /* */
}

/* */

Lumen::TExpected<const Lumen::FRenderBarrierCache::FPlan *, Lumen::FRendererError>
Lumen::FRenderBarrierCache::GetOrResolve ( const TSharedRef<RHI::IRHITexture> &InTarget ) noexcept
{
    if ( const FPlan *Cached = Find( InTarget.Get() ) )
    {
        return Cached;
    }
    return Resolve( InTarget );
}

/* */

Lumen::TExpected<void, Lumen::RHI::FRHIError> Lumen::RecordBarriers ( const FRenderBarrierCache::FPlan &InPlan,
                                                                      const ERenderTransitionRecordPoint InPoint,
                                                                      RHI::IRHICommandList &InCommandList ) noexcept
{
    for ( USize Index = 0U; Index < InPlan.TransitionCount; ++Index )
    {
        /**
         * INFO: Skip if the transition record point does not match the requested point.
         */

        if ( InPlan.RecordPoints.at( Index ) != InPoint )
        {
            continue;
        }

        /**
         * INFO: Apply the transition using the command list.
         */

        LUMEN_TRY_EXPECT_ERROR(
            InCommandList.Transition( TSpan<const RHI::FRHITransition>( &InPlan.Transitions.at( Index ), 1U ) ) );
    }

    return {};
}

/**
 * Private
 */

const Lumen::FRenderBarrierCache::FPlan *Lumen::FRenderBarrierCache::Find ( RHI::IRHITexture *InKey ) const noexcept
{
    return Algo::FindIf( Plans, [InKey] ( const FPlan &Plan )
    {
        return Plan.TargetKey == InKey;
    } );
}

/* */

Lumen::TExpected<const Lumen::FRenderBarrierCache::FPlan *, Lumen::FRendererError>
Lumen::FRenderBarrierCache::Resolve ( const TSharedRef<RHI::IRHITexture> &InTarget ) noexcept
{
    GraphBuilder.Reset();

    /**
     * INFO: Importing the target resource and declaring the target write pass.
     */

    LUMEN_EXPECT( Resource, ImportTargetResource( InTarget ) );

    /**
     * INFO: Declaring the target write pass.
     */

    LUMEN_EXPECT( Pass, DeclareTargetWritePass( Resource ) );

    /**
     * INFO: Compiling the barrier graph.
     */

    LUMEN_EXPECT( Compiled, CompileBarrierGraph() );

    /**
     * INFO: Storing the resolved plan.
     */

    return StoreResolvedPlan( InTarget, std::move( Compiled ) );
}

/* */

Lumen::TExpected<Lumen::FRenderResourceHandle, Lumen::FRenderError>
Lumen::FRenderBarrierCache::ImportTargetResource ( const TSharedRef<RHI::IRHITexture> &InTarget ) noexcept
{
    const FRenderImportedResourceDesc ResourceDesc = {
        .InitialState = RHI::ERHIResourceState::Common,
        .FinalState   = RHI::ERHIResourceState::Common,
        .InitialQueue = RHI::ERHIQueueType::Graphics,
        .FinalQueue   = RHI::ERHIQueueType::Graphics,
    };
    return GraphBuilder.Import( InTarget, ResourceDesc );
}

/* */

Lumen::TExpected<Lumen::FRenderPassHandle, Lumen::FRenderError>
Lumen::FRenderBarrierCache::DeclareTargetWritePass ( const FRenderResourceHandle InResource ) noexcept
{
    const FRenderPassDesc PassDesc = { .bHasSideEffects = true };

    const TExpected<FRenderPassHandle, FRenderError> Pass = GraphBuilder.AddPass( PassDesc );
    if ( not Pass ) [[unlikely]]
    {
        return Pass;
    }

    const FRenderExpected Written = GraphBuilder.Write( *Pass, InResource, RHI::ERHIResourceState::RenderTarget );
    if ( not Written ) [[unlikely]]
    {
        return MakeUnexpected( Written.Error() );
    }

    const FRenderExpected Exported = GraphBuilder.Export( InResource );
    if ( not Exported ) [[unlikely]]
    {
        return MakeUnexpected( Exported.Error() );
    }

    return Pass;
}

/* */

Lumen::TExpected<Lumen::FCompiledRenderGraph, Lumen::FRenderError> Lumen::FRenderBarrierCache::CompileBarrierGraph () noexcept
{
    return std::move( GraphBuilder ).Compile();
}

/* */

Lumen::TExpected<const Lumen::FRenderBarrierCache::FPlan *, Lumen::FRendererError>
Lumen::FRenderBarrierCache::StoreResolvedPlan ( const TSharedRef<RHI::IRHITexture> &InTarget,
                                                FCompiledRenderGraph &&InCompiled ) noexcept
{
    FPlan &Slot                                      = Plans.at( NextSlot );
    const TSpan<const FRenderTransition> Transitions = InCompiled.GetTransitions();
    if ( Transitions.size() > Slot.Transitions.size() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::GraphFailed,
                                "Compiled barrier graph exceeds the cached plan transition capacity." );
    }

    const USize TransitionCount = Transitions.size();

    /**
     * INFO: Capture record points before moving the compiled graph into the context.
     */

    TArray<ERenderTransitionRecordPoint, 4U> RecordPoints{};
    for ( USize Index = 0U; Index < TransitionCount; ++Index )
    {
        RecordPoints.at( Index ) = Transitions.at( Index ).RecordPoint;
    }

    /**
     * INFO: Resolve transitions into a staging array first, so a failed resolution
     * never corrupts the plan already cached in the slot.
     */

    TArray<RHI::FRHITransition, 4U> ResolvedTransitions{};
    FRenderGraphContext Context( std::move( InCompiled ) );
    for ( USize Index = 0U; Index < TransitionCount; ++Index )
    {
        LUMEN_EXPECT( Resolved, Context.ResolveTransition( Index ) );

        ResolvedTransitions.at( Index ) = Resolved;
    }

    /**
     * INFO: Commit the staged plan, then move to the next slot.
     */

    Slot.RecordPoints    = RecordPoints;
    Slot.Transitions     = ResolvedTransitions;
    Slot.TransitionCount = TransitionCount;
    Slot.TargetKey       = InTarget.Get();
    NextSlot             = ( NextSlot + 1ULL ) % Plans.size();
    return &Slot;
}
