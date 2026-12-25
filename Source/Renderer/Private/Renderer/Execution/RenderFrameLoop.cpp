/**
 * @file RenderFrameLoop.cpp
 * @brief Implements the per-frame orchestration.
 */

#include <Algo/Find.hpp>
#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Device/RHIDeviceStatus.hpp>
#include <Renderer/Backend/RenderPassEncoderAdapter.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderFrameLoop.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/RenderSnapshotView.hpp>
#include <utility>

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRenderFrameLoop, "RenderFrameLoop" );

/** @brief A frame status only holds integers: it is ordered and compared as a whole. */
Lumen::UInt64 ToNanoseconds ( const Lumen::Float64 InSeconds ) noexcept
{
    return static_cast<Lumen::UInt64>( InSeconds * 1.0e9 );
}

} // namespace

/**
 * Public
 */

Lumen::FRenderFrameLoop::FRenderFrameLoop ( FRenderFrameResources &InResources,
                                            FRendererAssets &InAssets,
                                            FRenderFeatureHost &InHost,
                                            TSharedPtr<IRenderFeature> InFeature,
                                            FRenderSnapshotStream &InStream,
                                            RHI::IRHIDevice &InDevice,
                                            const FRenderEnvironment &InEnvironment,
                                            const FRenderPathTracingShaderSet &InPathTracingShaders,
                                            const FRenderSettings &InSettings,
                                            const UInt64 InVideoMemoryTotalBytes ) noexcept
    : Resources( InResources ), Assets( InAssets ), Host( InHost ), Feature( std::move( InFeature ) ), Stream( InStream ),
      Device( InDevice ), Environment( InEnvironment ), PathTracingShaders( InPathTracingShaders ), Settings( InSettings ),
      VideoMemoryTotalBytes( InVideoMemoryTotalBytes )
{
}

/* */

void Lumen::FRenderFrameLoop::Render ( const FRenderFrameRequest &InFrame, FRenderFrameStatus &InOutStatus ) noexcept
{
    LastError.Reset();
    InOutStatus.LastRequestedFrame = InFrame.FrameIndex;
    InOutStatus.bHasCustomFeature  = Feature.IsValid();

    /**
     * INFO: Refuse the frame outright when the device is lost or closed.
     */

    const RHI::ERHIDeviceStatus DeviceStatus = Device.GetStatus();
    if ( DeviceStatus != RHI::ERHIDeviceStatus::Ready ) [[unlikely]]
    {
        SetError( { .Code    = ERendererError::RHIError,
                    .Message = DeviceStatus == RHI::ERHIDeviceStatus::Lost ? "RHI device is lost." : "RHI device is closed." } );
        InOutStatus.Result =
            DeviceStatus == RHI::ERHIDeviceStatus::Lost ? ERenderFrameResult::DeviceLost : ERenderFrameResult::DeviceClosed;
        return;
    }

    /**
     * INFO: Run the frame phases in order; each phase stops the frame by returning false with Result set.
     *       Acquire and Present are not work: they can wait for the screen.
     */

    const Float64 StartSeconds = HAL::FPlatformTime::Seconds();
    if ( not WaitForPreviousFrame( InFrame, InOutStatus ) )
    {
        return;
    }
    WaitingFrame.Reset();

    FRenderSnapshotView View{};
    if ( not ConsumeSnapshot( InFrame, InOutStatus, View ) or not SyncProxies( View, InOutStatus ) )
    {
        return;
    }

    const Float64 AcquireSeconds = HAL::FPlatformTime::Seconds();
    if ( not AcquirePresenterImage( InOutStatus ) )
    {
        return;
    }
    const Float64 AcquiredSeconds = HAL::FPlatformTime::Seconds();

    const FRenderFrameInput Frame = MakeFrameInput( View );
    if ( not RecordFrame( Frame, InOutStatus ) or not SubmitFrame( InOutStatus ) )
    {
        Host.DiscardStates();
        Resources.GpuTimer.Discard();
        return;
    }

    ++InOutStatus.RenderedFrameCount;
    InOutStatus.RenderBusyNanoseconds +=
        ToNanoseconds( ( AcquireSeconds - StartSeconds ) + ( HAL::FPlatformTime::Seconds() - AcquiredSeconds ) );
    InOutStatus.VideoMemoryBytes      = Device.GetResourceBytes();
    InOutStatus.VideoMemoryTotalBytes = VideoMemoryTotalBytes;

    /**
     * INFO: The image is handed to the screen now, even behind the work that still draws it. Waiting for the end of that
     *       work first would leave the GPU idle while this thread wakes up and asks for the presentation.
     */

    PresentAcquired( InOutStatus );
}

/* */

void Lumen::FRenderFrameLoop::Resize ( const FRenderExtent3D &InExtent, FRenderFrameStatus &InOutStatus ) noexcept
{
    LastError.Reset();
    const RHI::FRHIExtent3D Extent{ InExtent.Width, InExtent.Height, InExtent.Depth };
    if ( Extent == Resources.Target.GetExtent() )
    {
        return;
    }
    if ( not CompleteInFlightFrame( InOutStatus ) ) [[unlikely]]
    {
        LUMEN_LOG_WARNING( LogRenderFrameLoop, "Resize to {}x{} aborted: the in-flight frame did not complete (status {}).",
                           Extent.Width, Extent.Height, Lumen::Meta::EnumName( InOutStatus.Result ) );
        return;
    }
    /**
     * INFO: Both resizes use the NEW extent; the swapchain and the offscreen target stay in sync.
     */
    if ( Resources.Presenter )
    {
        TExpected<void, FRendererError> PresenterResized = Resources.Presenter->Resize( Extent );
        if ( not PresenterResized ) [[unlikely]]
        {
            LUMEN_LOG_WARNING( LogRenderFrameLoop, "Presenter resize to {}x{} failed ({}): {}", Extent.Width, Extent.Height,
                               Lumen::Meta::EnumName( PresenterResized.Error().Code ), PresenterResized.Error().Message );
            InOutStatus.Result = ToFrameResult( PresenterResized.Error().Code );
            SetError( std::move( PresenterResized ).Error() );
            return;
        }
    }
    TExpected<void, FRendererError> TargetResized = Resources.Target.Resize( Device, Extent );
    if ( not TargetResized ) [[unlikely]]
    {
        LUMEN_LOG_WARNING( LogRenderFrameLoop, "Render target resize to {}x{} failed ({}): {}", Extent.Width, Extent.Height,
                           Lumen::Meta::EnumName( TargetResized.Error().Code ), TargetResized.Error().Message );
        InOutStatus.Result = ToFrameResult( TargetResized.Error().Code );
        SetError( std::move( TargetResized ).Error() );
        return;
    }
    if ( Resources.RasterPass )
    {
        TExpected<void, FRendererError> PassResized = Resources.RasterPass->Resize( Device, Extent );
        if ( not PassResized ) [[unlikely]]
        {
            LUMEN_LOG_WARNING( LogRenderFrameLoop, "Raster resize to {}x{} failed ({}): {}", Extent.Width, Extent.Height,
                               Lumen::Meta::EnumName( PassResized.Error().Code ), PassResized.Error().Message );
            InOutStatus.Result = ToFrameResult( PassResized.Error().Code );
            SetError( std::move( PassResized ).Error() );
            return;
        }
    }
    if ( Resources.PathTracingPass )
    {
        TExpected<void, FRendererError> PassResized = Resources.PathTracingPass->Resize( Device, Extent );
        if ( not PassResized ) [[unlikely]]
        {
            LUMEN_LOG_WARNING( LogRenderFrameLoop, "Path tracing resize to {}x{} failed ({}): {}", Extent.Width, Extent.Height,
                               Lumen::Meta::EnumName( PassResized.Error().Code ), PassResized.Error().Message );
            InOutStatus.Result = ToFrameResult( PassResized.Error().Code );
            SetError( std::move( PassResized ).Error() );
            return;
        }
        InOutStatus.ExtensionFrameCount = static_cast<UInt64>( Resources.PathTracingPass->GetSampleCount() );
    }
    InOutStatus.Extent = InExtent;
    if ( Feature )
    {
        FRenderExtensionExpected FeatureResized = Feature->Resize( InExtent );
        if ( not FeatureResized ) [[unlikely]]
        {
            FRendererError Error = ConvertError( Internal::TErrorTag<FRendererError>{}, FeatureResized.Error() );
            LUMEN_LOG_WARNING( LogRenderFrameLoop, "Feature resize to {}x{} failed ({}): {}", InExtent.Width, InExtent.Height,
                               Lumen::Meta::EnumName( Error.Code ), Error.Message );
            InOutStatus.Result = ToFrameResult( Error.Code );
            SetError( std::move( Error ) );
        }
    }
    TExpected<void, FRendererError> PostResized = PostFeatures.Resize( InExtent );
    if ( not PostResized ) [[unlikely]]
    {
        LUMEN_LOG_WARNING( LogRenderFrameLoop, "Post feature resize to {}x{} failed ({}): {}", InExtent.Width, InExtent.Height,
                           Lumen::Meta::EnumName( PostResized.Error().Code ), PostResized.Error().Message );
        InOutStatus.Result = ToFrameResult( PostResized.Error().Code );
        SetError( std::move( PostResized ).Error() );
    }
}

/* */

void Lumen::FRenderFrameLoop::Shutdown ( FRenderFrameStatus &InOutStatus ) noexcept
{
    LastError.Reset();
    if ( Resources.Channel.HasSubmitted() and Resources.Channel.WaitPrevious( ShutdownWaitSeconds ) )
    {
        MapReadback( InOutStatus );
        PresentAcquired( InOutStatus );
    }
    InOutStatus.Result = ERenderFrameResult::Shutdown;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::AwaitInFlightFrame ( FRenderFrameStatus &InOutStatus ) noexcept
{
    LastError.Reset();
    if ( not bFrameInFlight )
    {
        return false;
    }

    /**
     * INFO: With no frame waiting and a free command list, the next request can be recorded at once: do not make it wait
     *       for the end of the frame in flight.
     */

    const UInt64 LastValue         = Resources.Channel.GetPreviousValue();
    const UInt64 BlockingValue     = GetBlockingValue();
    const Bool bCanRecord          = BlockingValue != LastValue and not WaitingFrame.HasValue();
    const UInt64 AwaitedValue      = WaitingFrame.HasValue() ? BlockingValue : LastValue;
    const RHI::FRHIExpected Waited = Resources.Channel.WaitFor( AwaitedValue, bCanRecord ? 0.0F : IdleWaitSeconds );
    if ( not Waited )
    {
        if ( Waited.Error().Code == RHI::ERHIErrorCode::Timeout )
        {
            return not bCanRecord;
        }
        bFrameInFlight = false;
        SetError( ConvertError( Internal::TErrorTag<FRendererError>{}, Waited.Error() ) );
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    InOutStatus.LastCompletedTimeline = AwaitedValue;
    static_cast<void>( CompletePrevious( InOutStatus ) );
    return false;
}

/* */

Lumen::TOptional<Lumen::FRenderFrameRequest> Lumen::FRenderFrameLoop::TakeWaitingFrame () noexcept
{
    const TOptional<FRenderFrameRequest> Frame = WaitingFrame;
    WaitingFrame.Reset();
    return Frame;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderFrameLoop::SwitchTechnique ( const ERenderTechnique InTechnique, FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( InTechnique == GetTechnique() )
    {
        return {};
    }
    if ( not CompleteInFlightFrame( InOutStatus, RequestedChangeWaitSeconds ) ) [[unlikely]]
    {
        return RendererFailure( ERendererError::RHIError,
                                "Technique switch aborted: the in-flight frame did not complete before its resources changed." );
    }

    if ( InTechnique == ERenderTechnique::PathTracing )
    {
        /**
         * INFO: Build first, install after: a failed creation keeps the raster path.
         */

        TOptional<FRenderPathTracingPass> NewPass;
        LUMEN_TRY( FRenderFrameResources::CreatePathTracingPassIfNeeded( NewPass, Device, Settings, PathTracingShaders,
                                                                         Resources.Target.GetExtent(), {}, true ) );
        Resources.PathTracingPass.Emplace( std::move( *NewPass ) );
        InOutStatus.ExtensionFrameCount = static_cast<UInt64>( Resources.PathTracingPass->GetSampleCount() );
    }
    else
    {
        Resources.PathTracingPass.Reset();
        InOutStatus.ExtensionFrameCount = 0ULL;
    }
    /**
     * INFO: The images the raster pass kept are older than what the other technique showed since.
     */
    if ( Resources.RasterPass )
    {
        Resources.RasterPass->ResetHistory();
    }
    InOutStatus.Technique = GetTechnique();
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameLoop::ApplySettings ( const FRenderSettings &InSettings,
                                                                                       FRenderFrameStatus &InOutStatus ) noexcept
{
    const Bool bNewScale =
        InSettings.Image.RenderScale != Settings.Image.RenderScale and ( Resources.PathTracingPass or Resources.RasterPass );
    const Bool bDropsFilter = Resources.FxaaPass and InSettings.AntiAliasing.Method != EAntiAliasingMethod::FXAA and
                              Settings.AntiAliasing.Method == EAntiAliasingMethod::FXAA;
    const Bool bNewTargets =
        bNewScale or bDropsFilter or
        ( Resources.RasterPass and Resources.RasterPass->ReplacesTargets( InSettings, Resources.Target.GetExtent() ) );
    if ( bNewTargets and not CompleteInFlightFrame( InOutStatus, RequestedChangeWaitSeconds ) ) [[unlikely]]
    {
        return RendererFailure( ERendererError::RHIError,
                                "Settings change aborted: the in-flight frame did not complete before its targets changed." );
    }
    /**
     * INFO: Both passes take the settings or neither does: the raster one only installs what it prepared once the path
     *       tracer, which changes nothing when it fails, has accepted them.
     */

    TOptional<FRenderRasterPass::FSettingsChange> RasterChange;
    if ( Resources.RasterPass )
    {
        LUMEN_EXPECT( Change, Resources.RasterPass->PrepareSettings( Device, InSettings, Resources.Target.GetExtent() ) );
        RasterChange.Emplace( std::move( Change ) );
    }
    if ( Resources.PathTracingPass )
    {
        LUMEN_TRY( Resources.PathTracingPass->ApplySettings( Device, InSettings, Resources.Target.GetExtent() ) );
    }
    if ( RasterChange )
    {
        Resources.RasterPass->CommitSettings( std::move( *RasterChange ) );
    }
    if ( bDropsFilter )
    {
        Resources.FxaaPass->Release();
    }
    Settings = InSettings;
    return {};
}

/* */

const Lumen::FRenderSettings &Lumen::FRenderFrameLoop::GetSettings () const noexcept
{
    return Settings;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameLoop::AddPostFeature ( FRenderPostFeature InFeature,
                                                                                        FRenderFrameStatus &InOutStatus ) noexcept
{
    /**
     * INFO: Initialization creates and may upload GPU objects with control-time submissions, which must not
     *       share a timeline value with a frame still in flight.
     */

    if ( not CompleteInFlightFrame( InOutStatus ) ) [[unlikely]]
    {
        return RendererFailure( ERendererError::RHIError,
                                "Post feature addition aborted: the in-flight frame did not complete." );
    }

    const RHI::FRHIExtent3D &Extent = Resources.Target.GetExtent();
    LUMEN_TRY( PostFeatures.Add( Host, std::move( InFeature ),
                                 { .Width = Extent.Width, .Height = Extent.Height, .Depth = Extent.Depth } ) );
    Resources.Channel.SyncTimeline();
    return {};
}

/* */

void Lumen::FRenderFrameLoop::RemovePostFeature ( const FStringView InName, FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( not CompleteInFlightFrame( InOutStatus ) ) [[unlikely]]
    {
        LUMEN_LOG_WARNING( LogRenderFrameLoop, "Post feature '{}' removal aborted: the in-flight frame did not complete.",
                           InName );
        return;
    }
    static_cast<void>( PostFeatures.Remove( InName ) );
}

/* */

Lumen::ERenderTechnique Lumen::FRenderFrameLoop::GetTechnique () const noexcept
{
    return Resources.PathTracingPass ? ERenderTechnique::PathTracing : ERenderTechnique::Raster;
}

/* */

void Lumen::FRenderFrameLoop::EvictUnusedPipelines () noexcept
{
    if ( Resources.ForwardPass )
    {
        Resources.ForwardPass->EvictUnused( Assets );
    }
}

/* */

Lumen::USize Lumen::FRenderFrameLoop::GetPipelineCacheSize () const noexcept
{
    return Resources.ForwardPass ? Resources.ForwardPass->GetPipelineCacheSize() : 0ULL;
}

/* */

void Lumen::FRenderFrameLoop::SetSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept
{
    if ( Resources.RasterPass )
    {
        Resources.RasterPass->SetUniformSkyOverrideForTest( InRadiance );
    }
    if ( Resources.PathTracingPass )
    {
        Resources.PathTracingPass->SetUniformSkyOverrideForTest( InRadiance );
    }
}

/* */

Lumen::TOptional<Lumen::FRendererError> Lumen::FRenderFrameLoop::TakeLastError () noexcept
{
    TOptional<FRendererError> Error = std::move( LastError );
    LastError.Reset();
    return Error;
}

/**
 * Private
 */

Lumen::ERenderFrameResult Lumen::FRenderFrameLoop::ToFrameResult ( const Lumen::ERendererError InError ) noexcept
{
    /**
     * INFO: Single mapping from component failures to observable frame results.
     */

    switch ( InError )
    {
    case Lumen::ERendererError::SwapchainOutOfDate:
        return Lumen::ERenderFrameResult::SwapchainOutOfDate;
    case Lumen::ERendererError::GraphFailed:
        return Lumen::ERenderFrameResult::GraphError;
    case Lumen::ERendererError::CapacityExceeded:
        return Lumen::ERenderFrameResult::CapacityExceeded;
    default:
        return Lumen::ERenderFrameResult::RHIError;
    }
}

/* */

void Lumen::FRenderFrameLoop::SetError ( FRendererError InError ) noexcept
{
    LastError.Emplace( std::move( InError ) );
}

/* */

Lumen::UInt64 Lumen::FRenderFrameLoop::GetBlockingValue () const noexcept
{
    const Bool bGpuKeepsAhead = Resources.Presenter and ( Resources.PathTracingPass or Resources.RasterPass ) and
                                not Resources.Readback and not Feature and PostFeatures.IsEmpty();
    return bGpuKeepsAhead ? Resources.Channel.GetReusableValue() : Resources.Channel.GetPreviousValue();
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::WaitForPreviousFrame ( const FRenderFrameRequest &InFrame,
                                                            FRenderFrameStatus &InOutStatus ) noexcept
{
    /**
     * INFO: Non-blocking probe. While the GPU has enough work, only the newest frame asked for is kept: it is rendered as
     *       soon as it can be, instead of waiting for the next request. A frame already consumed is not.
     */

    FRenderFrameChannel &Channel = Resources.Channel;
    if ( Channel.HasSubmitted() )
    {
        const UInt64 BlockingValue     = GetBlockingValue();
        const RHI::FRHIExpected Waited = Channel.WaitFor( BlockingValue, 0.0F );
        if ( not Waited )
        {
            if ( Waited.Error().Code == RHI::ERHIErrorCode::Timeout )
            {
                InOutStatus.Result = ERenderFrameResult::Dropped;
                if ( InFrame.FrameIndex > InOutStatus.LastConsumedFrame )
                {
                    WaitingFrame.Emplace( InFrame );
                    InOutStatus.Result = ERenderFrameResult::Enqueued;
                }
                return false;
            }
            SetError( ConvertError( Internal::TErrorTag<FRendererError>{}, Waited.Error() ) );
            InOutStatus.Result = ERenderFrameResult::RHIError;
            return false;
        }
        InOutStatus.LastCompletedTimeline = BlockingValue;
        if ( not CompletePrevious( InOutStatus ) )
        {
            return false;
        }
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::ConsumeSnapshot ( const FRenderFrameRequest &InFrame,
                                                       FRenderFrameStatus &InOutStatus,
                                                       FRenderSnapshotView &OutView ) noexcept
{
    /**
     * INFO: The render executor is the only reader allowed to swap this stream.
     */

    static_cast<void>( Stream.SwapReadBuffers() );
    OutView                          = Stream.GetReadSnapshot();
    InOutStatus.LastConsumedFrame    = InFrame.FrameIndex;
    InOutStatus.LastConsumedSequence = OutView.Header.SnapshotSequence;
    InOutStatus.DroppedSnapshotCount = Stream.GetDroppedSnapshotCount();

    /**
     * INFO: Snapshot sequences start at one; a zero WorldId is the only "no publication yet" marker.
     */

    if ( OutView.Header.WorldId == 0ULL )
    {
        InOutStatus.Result = ERenderFrameResult::Idle;
        return false;
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::SyncProxies ( const FRenderSnapshotView &InView, FRenderFrameStatus &InOutStatus ) noexcept
{
    const TExpected<void, FRendererError> Initialized = EnsureForwardPass();
    if ( not Initialized ) [[unlikely]]
    {
        InOutStatus.Result = ToFrameResult( Initialized.Error().Code );
        SetError( std::move( Initialized ).Error() );
        return false;
    }

    InOutStatus.SnapshotMeshCount  = static_cast<UInt64>( InView.Meshes.size() );
    InOutStatus.RejectedProxyCount = 0ULL;
    InOutStatus.bHasActiveCamera   = InView.FindActiveCamera() != nullptr;
    InOutStatus.bHasForwardPass    = ( Resources.ForwardPass or Resources.RasterPass ) and not Resources.PathTracingPass;
    if ( Resources.ForwardPass or Resources.RasterPass or Resources.PathTracingPass )
    {
        UInt32 RejectedCount                   = 0U;
        TExpected<void, FRendererError> Synced = Assets.SyncProxies( InView, RejectedCount );
        if ( not Synced ) [[unlikely]]
        {
            InOutStatus.Result = ToFrameResult( Synced.Error().Code );
            SetError( std::move( Synced ).Error() );
            return false;
        }
        InOutStatus.ProxyCount         = static_cast<UInt64>( Assets.GetSize() );
        InOutStatus.RejectedProxyCount = RejectedCount;
    }
    if ( Resources.PathTracingPass )
    {
        InOutStatus.ExtensionFrameCount = static_cast<UInt64>( Resources.PathTracingPass->GetSampleCount() );
    }
    return true;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameLoop::EnsureForwardPass () noexcept
{
    /**
     * INFO: An explicit shader set keeps its eagerly created default. Without one, the first
     *       registered material that brings shaders seeds the built-in pass on the render thread;
     *       path tracing sessions never construct a forward pass.
     */

    if ( Feature or Resources.ForwardPass or Resources.PathTracingPass )
    {
        return {};
    }
    const TSpan<const FRenderMaterialAsset> Materials = Assets.GetMaterials();
    const auto *const Material = Algo::FindIf( Materials, [] ( const FRenderMaterialAsset &InMaterial ) noexcept
    {
        return InMaterial.Shaders.IsValid();
    } );
    if ( Material == nullptr )
    {
        return {};
    }

    LUMEN_EXPECT( ForwardPass, FRenderForwardPass::Create( Device, *Material->Shaders ) );
    Resources.ForwardPass.Emplace( std::move( ForwardPass ) );
    return {};
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::AcquirePresenterImage ( FRenderFrameStatus &InOutStatus ) noexcept
{
    /**
     * INFO: A suboptimal swapchain still renders this frame; only acquire failure stops it. An image acquired by a frame
     *       that failed before its submission is still ours: it serves this one.
     */

    if ( Resources.Presenter and not Resources.Presenter->HasAcquired() )
    {
        const TExpected<void, FRendererError> Acquired = Resources.Presenter->Acquire();
        if ( not Acquired ) [[unlikely]]
        {
            LUMEN_LOG_WARNING( LogRenderFrameLoop, "Swapchain acquire failed ({}): {}",
                               Lumen::Meta::EnumName( Acquired.Error().Code ), Acquired.Error().Message );
            InOutStatus.Result = ToFrameResult( Acquired.Error().Code );
            SetError( std::move( Acquired ).Error() );
            return false;
        }
        if ( Resources.Presenter->IsSuboptimal() )
        {
            InOutStatus.Result = ERenderFrameResult::SwapchainSuboptimal;
        }
    }
    return true;
}

/* */

Lumen::FRenderFrameInput Lumen::FRenderFrameLoop::MakeFrameInput ( const FRenderSnapshotView &InView ) noexcept
{
    /**
     * INFO: Presenting frames draw into the acquired image; headless frames draw into the offscreen target.
     *       The clear is a fixed opaque black: the default path must present a stable background,
     *       never a per-frame diagnostic ramp.
     */

    return FRenderFrameInput{
        .Snapshot = InView,
        .Texture  = Resources.Presenter ? Resources.Presenter->GetAcquiredTexture() : Resources.Target.GetTexture(),
        .View     = Resources.Presenter ? Resources.Presenter->GetAcquiredView() : Resources.Target.GetView(),
        .Extent   = Resources.Target.GetExtent(),
        .Clear    = RHI::FRHIColorClearValue{ .Color = { 0.0F, 0.0F, 0.0F, 1.0F } },
    };
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::CompletePrevious ( FRenderFrameStatus &InOutStatus ) noexcept
{
    bFrameInFlight = false;
    Resources.GpuTimer.Collect( Resources.Channel.GetQueue().GetCompletedValue(), InOutStatus );
    MapReadback( InOutStatus );
    if ( InOutStatus.Result == ERenderFrameResult::RHIError )
    {
        return false;
    }
    TExpected<void, FRendererError> Reset = Resources.Channel.ResetAllocator();
    if ( not Reset ) [[unlikely]]
    {
        InOutStatus.Result = ToFrameResult( Reset.Error().Code );
        SetError( std::move( Reset ).Error() );
        return false;
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::CompleteInFlightFrame ( FRenderFrameStatus &InOutStatus,
                                                             const Float32 InTimeoutSeconds ) noexcept
{
    FRenderFrameChannel &Channel = Resources.Channel;
    if ( not Channel.HasSubmitted() )
    {
        return true;
    }
    const RHI::FRHIExpected Waited = Channel.WaitPrevious( InTimeoutSeconds );
    if ( not Waited ) [[unlikely]]
    {
        LUMEN_LOG_WARNING( LogRenderFrameLoop, "Waiting for the in-flight frame failed ({}): {}",
                           Lumen::Meta::EnumName( Waited.Error().Code ), Waited.Error().Message );
        SetError( ConvertError( Internal::TErrorTag<FRendererError>{}, Waited.Error() ) );
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    return CompletePrevious( InOutStatus );
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::RecordFrame ( const FRenderFrameInput &InFrame, FRenderFrameStatus &InOutStatus ) noexcept
{
    RHI::IRHICommandList &CommandList = Resources.Channel.GetCommandList();
    const RHI::FRHIExpected Begun     = CommandList.Begin();
    if ( not Begun ) [[unlikely]]
    {
        SetError( ConvertError( Internal::TErrorTag<FRendererError>{}, Begun.Error() ) );
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    Resources.GpuTimer.Begin( CommandList );
    InOutStatus.ActiveAntiAliasing = GetActiveAntiAliasing();
    if ( Feature ? not RecordFeature( InFrame, InOutStatus ) : not RecordContent( InFrame, InOutStatus ) )
    {
        return false;
    }
    if ( not RecordPostFeatures( InFrame, InOutStatus ) )
    {
        return false;
    }
    if ( Resources.Readback )
    {
        const TExpected<void, FRendererError> Copied =
            Resources.Readback->RecordCopy( CommandList, InFrame.Texture, InFrame.Extent );
        if ( not Copied ) [[unlikely]]
        {
            InOutStatus.Result = ToFrameResult( Copied.Error().Code );
            SetError( std::move( Copied ).Error() );
            return false;
        }
    }
    Resources.GpuTimer.End( CommandList );
    const RHI::FRHIExpected Ended = CommandList.End();
    if ( not Ended ) [[unlikely]]
    {
        SetError( ConvertError( Internal::TErrorTag<FRendererError>{}, Ended.Error() ) );
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    return true;
}

/* */

Lumen::EAntiAliasingMethod Lumen::FRenderFrameLoop::GetActiveAntiAliasing () const noexcept
{
    /**
     * INFO: A custom feature draws its own image. FXAA filters the image of either technique; MSAA and TAA belong to
     *       the raster pass: the path tracer rasterizes no triangle and keeps a history of its own.
     */

    const EAntiAliasingMethod Requested = Settings.AntiAliasing.Method;
    if ( Feature )
    {
        return EAntiAliasingMethod::None;
    }
    if ( Requested == EAntiAliasingMethod::FXAA )
    {
        return Resources.FxaaPass ? Requested : EAntiAliasingMethod::None;
    }
    return Resources.RasterPass and not Resources.PathTracingPass ? Requested : EAntiAliasingMethod::None;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::RecordContent ( const FRenderFrameInput &InFrame, FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( InOutStatus.ActiveAntiAliasing != EAntiAliasingMethod::FXAA )
    {
        return RecordDefault( InFrame, InOutStatus );
    }

    TExpected<FRenderFrameInput, FRendererError> Redirected = Resources.FxaaPass->Redirect( Device, InFrame );
    if ( not Redirected ) [[unlikely]]
    {
        InOutStatus.Result = ToFrameResult( Redirected.Error().Code );
        SetError( std::move( Redirected ).Error() );
        return false;
    }
    if ( not RecordDefault( *Redirected, InOutStatus ) )
    {
        return false;
    }

    TExpected<void, FRendererError> Filtered =
        Resources.FxaaPass->Record( Resources.Channel.GetCommandList(), InFrame, Settings.AntiAliasing.Fxaa );
    if ( not Filtered ) [[unlikely]]
    {
        InOutStatus.Result = ToFrameResult( Filtered.Error().Code );
        SetError( std::move( Filtered ).Error() );
        return false;
    }
    ++InOutStatus.DrawCallCount;
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::RecordDefault ( const FRenderFrameInput &InFrame, FRenderFrameStatus &InOutStatus ) noexcept
{
    RHI::IRHICommandList &CommandList = Resources.Channel.GetCommandList();
    if ( Resources.PathTracingPass )
    {
        const TExpected<UInt32, FRendererError> Draws =
            Resources.PathTracingPass->Record( CommandList, Device, Resources.Channel.GetQueue(), InFrame, Assets, Environment );
        if ( not Draws ) [[unlikely]]
        {
            InOutStatus.Result = ToFrameResult( Draws.Error().Code );
            SetError( std::move( Draws ).Error() );
            return false;
        }
        InOutStatus.DrawCallCount += *Draws;
        return true;
    }
    TSharedPtr<RHI::IRHITextureView> SceneDepth;
    if ( Resources.RasterPass )
    {
        const TExpected<UInt32, FRendererError> Draws =
            Resources.RasterPass->Record( CommandList, Device, InFrame, Assets, Environment );
        if ( not Draws ) [[unlikely]]
        {
            InOutStatus.Result = ToFrameResult( Draws.Error().Code );
            SetError( std::move( Draws ).Error() );
            return false;
        }
        InOutStatus.DrawCallCount += *Draws;
        SceneDepth = Resources.RasterPass->GetSceneDepth();
    }
    if ( Resources.ForwardPass )
    {
        const TExpected<UInt32, FRendererError> Draws =
            Resources.ForwardPass->Record( CommandList, Device, InFrame, Assets, SceneDepth );
        if ( not Draws ) [[unlikely]]
        {
            InOutStatus.Result = ToFrameResult( Draws.Error().Code );
            SetError( std::move( Draws ).Error() );
            return false;
        }
        InOutStatus.DrawCallCount += *Draws;
        return true;
    }
    if ( Resources.RasterPass )
    {
        return true;
    }
    SetRenderingTarget( ClearDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    const RHI::FRHIExpected ClearBegun = CommandList.BeginRendering( ClearDesc );
    if ( not ClearBegun ) [[unlikely]]
    {
        SetError( ConvertError( Internal::TErrorTag<FRendererError>{}, ClearBegun.Error() ) );
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    const RHI::FRHIExpected ClearEnded = CommandList.EndRendering();
    if ( not ClearEnded ) [[unlikely]]
    {
        SetError( ConvertError( Internal::TErrorTag<FRendererError>{}, ClearEnded.Error() ) );
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::RecordFeature ( const FRenderFrameInput &InFrame, FRenderFrameStatus &InOutStatus ) noexcept
{
    const TPair<FRenderTextureRef, FRenderTextureViewRef> Wrapped = Host.WrapExternalTexture( InFrame.Texture, InFrame.View );
    FRenderPassEncoderAdapter Encoder( Resources.Channel.GetCommandList() );
    const FRenderFrameExtensionContext Context{
        .Snapshot      = InFrame.Snapshot,
        .Host          = Host,
        .Encoder       = Encoder,
        .TargetTexture = Wrapped.first,
        .TargetView    = Wrapped.second,
        .Extent        = { .Width = InFrame.Extent.Width, .Height = InFrame.Extent.Height, .Depth = InFrame.Extent.Depth },
        .Status        = InOutStatus,
    };
    const FRenderExtensionExpected Recorded = Feature->Record( Context );
    if ( not Recorded ) [[unlikely]]
    {
        FRendererError Error = ConvertError( Internal::TErrorTag<FRendererError>{}, Recorded.Error() );
        InOutStatus.Result   = ToFrameResult( Error.Code );
        SetError( std::move( Error ) );
        return false;
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::RecordPostFeatures ( const FRenderFrameInput &InFrame,
                                                          FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( PostFeatures.IsEmpty() )
    {
        return true;
    }

    /**
     * INFO: The state the main content left the target in is known here but not yet committed (committed states
     *       move after submission), so it is stated explicitly: a main feature ends in Present, the default
     *       recorders in Common.
     */

    const TPair<FRenderTextureRef, FRenderTextureViewRef> Wrapped = Host.WrapExternalTexture( InFrame.Texture, InFrame.View );
    if ( FRenderTextureObject *const Target = AsOpaque<FRenderTextureObject>( Wrapped.first ) )
    {
        Target->CommittedState = Feature ? RHI::ERHIResourceState::Present : RHI::ERHIResourceState::Common;
    }

    FRenderPassEncoderAdapter Encoder( Resources.Channel.GetCommandList() );
    const FRenderFrameExtensionContext Context{
        .Snapshot      = InFrame.Snapshot,
        .Host          = Host,
        .Encoder       = Encoder,
        .TargetTexture = Wrapped.first,
        .TargetView    = Wrapped.second,
        .Extent        = { .Width = InFrame.Extent.Width, .Height = InFrame.Extent.Height, .Depth = InFrame.Extent.Depth },
        .Status        = InOutStatus,
    };
    TExpected<void, FRendererError> Recorded = PostFeatures.Record( Context );
    if ( not Recorded ) [[unlikely]]
    {
        InOutStatus.Result = ToFrameResult( Recorded.Error().Code );
        SetError( std::move( Recorded ).Error() );
        return false;
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::SubmitFrame ( FRenderFrameStatus &InOutStatus ) noexcept
{
    TSharedPtr<RHI::IRHISemaphore> AcquireSemaphore;
    if ( Resources.Presenter )
    {
        AcquireSemaphore = Resources.Presenter->GetAcquireSemaphore();
    }
    const TExpected<UInt64, FRendererError> Value = Resources.Channel.Submit( AcquireSemaphore );
    if ( not Value ) [[unlikely]]
    {
        InOutStatus.Result = ToFrameResult( Value.Error().Code );
        SetError( std::move( Value ).Error() );
        return false;
    }
    InOutStatus.LastSubmittedTimeline = *Value;
    Resources.GpuTimer.Commit( *Value );
    if ( Resources.PathTracingPass and not Feature )
    {
        Resources.PathTracingPass->Commit( InOutStatus );
    }
    else if ( Resources.RasterPass and not Feature )
    {
        Resources.RasterPass->Commit();
    }
    if ( Feature )
    {
        Feature->Commit( *Value, InOutStatus );
    }
    if ( not PostFeatures.IsEmpty() )
    {
        PostFeatures.Commit( *Value, InOutStatus );
    }
    if ( Feature or not PostFeatures.IsEmpty() )
    {
        Host.CommitStates();
    }
    const RHI::FRHIExpected Completion = Resources.Channel.WaitFor( *Value, 0.0F );
    if ( not Completion )
    {
        if ( Completion.Error().Code == RHI::ERHIErrorCode::Timeout )
        {
            bFrameInFlight     = true;
            InOutStatus.Result = ERenderFrameResult::Enqueued;
            return true;
        }
        SetError( ConvertError( Internal::TErrorTag<FRendererError>{}, Completion.Error() ) );
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    InOutStatus.LastCompletedTimeline = *Value;
    if ( InOutStatus.Result != ERenderFrameResult::SwapchainSuboptimal )
    {
        InOutStatus.Result = ERenderFrameResult::Completed;
    }
    MapReadback( InOutStatus );
    return true;
}

/* */

void Lumen::FRenderFrameLoop::PresentAcquired ( FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( not Resources.Presenter or not Resources.Presenter->HasAcquired() )
    {
        return;
    }
    const TExpected<void, FRendererError> Presented = Resources.Presenter->Present( Resources.Channel.GetQueue() );
    if ( not Presented ) [[unlikely]]
    {
        LUMEN_LOG_WARNING( LogRenderFrameLoop, "Swapchain present failed ({}): {}",
                           Lumen::Meta::EnumName( Presented.Error().Code ), Presented.Error().Message );
        InOutStatus.Result = ToFrameResult( Presented.Error().Code );
        SetError( std::move( Presented ).Error() );
        return;
    }

    const Float64 PresentSeconds = HAL::FPlatformTime::Seconds();
    if ( LastPresentSeconds )
    {
        InOutStatus.PreviousPresentIntervalNanoseconds = InOutStatus.LastPresentIntervalNanoseconds;
        InOutStatus.LastPresentIntervalNanoseconds     = ToNanoseconds( PresentSeconds - *LastPresentSeconds );
    }
    LastPresentSeconds.Emplace( PresentSeconds );
    ++InOutStatus.PresentCount;
    if ( InOutStatus.Result == ERenderFrameResult::SwapchainSuboptimal or InOutStatus.Result == ERenderFrameResult::Enqueued or
         InOutStatus.Result == ERenderFrameResult::Completed )
    {
        InOutStatus.Result = ERenderFrameResult::Presented;
    }
}

/* */

void Lumen::FRenderFrameLoop::MapReadback ( FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( not Resources.Readback )
    {
        return;
    }
    TExpected<void, FRendererError> Mapped = Resources.Readback->Map();
    if ( not Mapped )
    {
        SetError( std::move( Mapped ).Error() );
        return;
    }
    /**
     * INFO: The span points into the readback ring; valid until the next consumed frame reuses it.
     */
    InOutStatus.ReadbackByteCount = static_cast<UInt64>( Resources.Readback->GetData()->size() );
    if ( InOutStatus.Result != ERenderFrameResult::RHIError )
    {
        InOutStatus.Result = ERenderFrameResult::ReadbackReady;
    }
}
