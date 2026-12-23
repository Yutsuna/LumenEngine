/**
 * @file OpenGLCommandReplayQuery.cpp
 * @brief Replays query-begin, query-end and result-poll commands.
 */

#include <RHIOpenGL/Commands/OpenGLCommandReplay.hpp>

#include <Memory/SharedPtr.hpp>
#include <RHI/Queries/IRHIQueryPool.hpp>
#include <RHI/Types/RHIError.hpp>
#include <RHI/Validation/RHIValidation.hpp>

#include <RHIOpenGL/Synchronization/OpenGLQueryPool.hpp>

#include <Templates/Function.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Unexpected.hpp>

/**
 * Public
 */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandBeginQuery ( const Lumen::RHIOpenGL::FOpenGLQueryPayload &InPayload,
                                                                     Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    if ( InPayload.Pool == nullptr or InPayload.Query == 0U )
    {
        return Lumen::MakeUnexpected( Lumen::RHI::MakeRHIInvalidQuery( "The query payload is incomplete." ) );
    }

    /**
     * INFO: an absolute timestamp is captured by glQueryCounter at EndQuery; BeginQuery only marks CPU state.
     */

    if ( InPayload.Target == Lumen::RHIOpenGL::GlTimestamp )
    {
        return {};
    }
    InState.Dispatch.BeginQuery( InPayload.Target, InPayload.Query );
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandEndQuery ( const Lumen::RHIOpenGL::FOpenGLQueryPayload &InPayload,
                                                                   Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    if ( InPayload.Pool == nullptr or InPayload.PoolIndex >= InState.QueryPools.size() )
    {
        return Lumen::MakeUnexpected( Lumen::RHI::MakeRHIInvalidQuery( "The query pool snapshot is missing." ) );
    }
    const Lumen::TSharedPtr<Lumen::RHI::IRHIQueryPool> RetainedPool = InState.QueryPools[InPayload.PoolIndex];
    if ( not RetainedPool )
    {
        return Lumen::MakeUnexpected( Lumen::RHI::MakeRHIInvalidQuery( "The query pool was released." ) );
    }
    if ( InPayload.Target == Lumen::RHIOpenGL::GlTimestamp )
    {
        InState.Dispatch.QueryCounter( InPayload.Query, InPayload.Target );
    }
    else
    {
        InState.Dispatch.EndQuery( InPayload.Target );
    }

    const Lumen::RHIOpenGL::FGLDispatchTable &Dispatch = InState.Dispatch;
    const Lumen::RHI::FRHITimelineValue Completion     = InState.Completion;

    auto Poll = [&Dispatch, RetainedPool, Query = InPayload.Query, Index = InPayload.Index, Generation = InPayload.Generation,
                 Completion, Attempts = Lumen::USize{ 0U }] () mutable noexcept -> Lumen::Bool
    {
        Lumen::RHIOpenGL::GLuint Available = 0U;
        Dispatch.GetQueryObjectuiv( Query, Lumen::RHIOpenGL::GlQueryResultAvailable, &Available );
        Lumen::RHIOpenGL::GLuint64 Value = 0ULL;

        if ( Available != 0U )
        {
            Dispatch.GetQueryObjectui64v( Query, Lumen::RHIOpenGL::GlQueryResult, &Value );
        }
        else if ( ++Attempts < 10000U )
        {
            return false;
        }

        /* Give up: publish a zero result so the slot leaves Pending and can be reused. */
        const Lumen::TOptional<Lumen::RHIOpenGL::FOpenGLQueryPool *> Native =
            Lumen::RHI::TryUnwrapRHIBackend<Lumen::RHIOpenGL::FOpenGLQueryPool>( RetainedPool.Get() );
        if ( Native )
        {
            ( void )( *Native )->PublishResult( Index, Generation, static_cast<Lumen::UInt64>( Value ), Completion );
        }
        return true;
    };
    InState.Context.GetExecutor()->TrackQueryPoll( Lumen::TFunction<Lumen::Bool()>( Poll ) );
    return {};
}
