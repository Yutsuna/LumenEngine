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
        const Bool bLost   = DeviceStatus == RHI::ERHIDeviceStatus::Lost;
        InOutStatus.Result = bLost ? ERenderFrameResult::DeviceLost : ERenderFrameResult::DeviceClosed;
        LastError.Emplace( FRendererError{ .Code    = ERendererError::RHIError,
                                           .Message = bLost ? "RHI device is lost." : "RHI device is closed." } );
        return;
    }

    /**
     * INFO: Run the frame phases in order; a phase that stops the frame leaves its reason in Result.
     *       Acquire and Present are not work: they can wait for the screen.
     */

    const Float64 StartSeconds = HAL::FPlatformTime::Seconds();
    if ( not WaitForPreviousFrame( InFrame, InOutStatus ) )
    {
        return;
    }
    WaitingFrame.Reset();

    FRenderSnapshotView View{};
    if ( not ConsumeSnapshot( InFrame, InOutStatus, View ) or not Check( SyncProxies( View, InOutStatus ), InOutStatus ) )
    {
        return;
    }

    const Float64 AcquireSeconds = HAL::FPlatformTime::Seconds();
    if ( not AcquirePresenterImage( InOutStatus ) )
    {
        return;
    }
    const Float64 AcquiredSeconds = HAL::FPlatformTime::Seconds();

    if ( not Check( RecordFrame( MakeFrameInput( View ), InOutStatus ), InOutStatus ) or
         not Check( SubmitFrame( InOutStatus ), InOutStatus ) )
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

    if ( Resources.Presenter and not CheckLogged( Resources.Presenter->Resize( Extent ), "Presenter resize", InOutStatus ) )
    {
        return;
    }
    if ( not CheckLogged( Resources.Target.Resize( Device, Extent ), "Render target resize", InOutStatus ) )
    {
        return;
    }
    if ( Resources.RasterPass and
         not CheckLogged( Resources.RasterPass->Resize( Device, Extent ), "Raster resize", InOutStatus ) )
    {
        return;
    }
    if ( Resources.PathTracingPass )
    {
        if ( not CheckLogged( Resources.PathTracingPass->Resize( Device, Extent ), "Path tracing resize", InOutStatus ) )
        {
            return;
        }
        InOutStatus.ExtensionFrameCount = static_cast<UInt64>( Resources.PathTracingPass->GetSampleCount() );
    }
    InOutStatus.Extent = InExtent;

    /**
     * INFO: The features are all told of the new extent, even past one that refuses it.
     */

    if ( Feature )
    {
        static_cast<void>( CheckLogged( ResizeFeature( InExtent ), "Feature resize", InOutStatus ) );
    }
    static_cast<void>( CheckLogged( PostFeatures.Resize( InExtent ), "Post feature resize", InOutStatus ) );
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
        Fail( ConvertError( Internal::TErrorTag<FRendererError>{}, Waited.Error() ), InOutStatus );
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

        LUMEN_EXPECT( NewPass,
                      FRenderPathTracingPass::Create( Device, Settings, PathTracingShaders, Resources.Target.GetExtent(), {} ) );
        Resources.PathTracingPass.Emplace( std::move( NewPass ) );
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

void Lumen::FRenderFrameLoop::Fail ( FRendererError InError, FRenderFrameStatus &InOutStatus ) noexcept
{
    InOutStatus.Result = ToFrameResult( InError.Code );
    LastError.Emplace( std::move( InError ) );
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::Check ( TExpected<void, FRendererError> InResult, FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( not InResult ) [[unlikely]]
    {
        Fail( std::move( InResult ).Error(), InOutStatus );
        return false;
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::CheckLogged ( TExpected<void, FRendererError> InResult,
                                                   const FStringView InOperation,
                                                   FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( not InResult ) [[unlikely]]
    {
        LUMEN_LOG_WARNING( LogRenderFrameLoop, "{} failed ({}): {}", InOperation, Lumen::Meta::EnumName( InResult.Error().Code ),
                           InResult.Error().Message );
    }
    return Check( std::move( InResult ), InOutStatus );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameLoop::ResizeFeature ( const FRenderExtent3D &InExtent ) noexcept
{
    LUMEN_TRY( Feature->Resize( InExtent ) );
    return {};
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
            Fail( ConvertError( Internal::TErrorTag<FRendererError>{}, Waited.Error() ), InOutStatus );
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

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameLoop::SyncProxies ( const FRenderSnapshotView &InView,
                                                                                     FRenderFrameStatus &InOutStatus ) noexcept
{
    LUMEN_TRY( EnsureForwardPass() );

    InOutStatus.SnapshotMeshCount  = static_cast<UInt64>( InView.Meshes.size() );
    InOutStatus.RejectedProxyCount = 0ULL;
    InOutStatus.bHasActiveCamera   = InView.FindActiveCamera() != nullptr;
    InOutStatus.bHasForwardPass    = ( Resources.ForwardPass or Resources.RasterPass ) and not Resources.PathTracingPass;
    if ( Resources.ForwardPass or Resources.RasterPass or Resources.PathTracingPass )
    {
        UInt32 RejectedCount = 0U;
        LUMEN_TRY( Assets.SyncProxies( InView, RejectedCount ) );
        InOutStatus.ProxyCount         = static_cast<UInt64>( Assets.GetSize() );
        InOutStatus.RejectedProxyCount = RejectedCount;
    }
    if ( Resources.PathTracingPass )
    {
        InOutStatus.ExtensionFrameCount = static_cast<UInt64>( Resources.PathTracingPass->GetSampleCount() );
    }
    return {};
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
    const TSpan<const FRenderMaterialAssetDesc> Materials = Assets.GetMaterials();
    const auto *const Material = Algo::FindIf( Materials, [] ( const FRenderMaterialAssetDesc &InMaterial ) noexcept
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
        if ( not CheckLogged( Resources.Presenter->Acquire(), "Swapchain acquire", InOutStatus ) )
        {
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
    return Check( Resources.Channel.ResetAllocator(), InOutStatus );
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
        Fail( ConvertError( Internal::TErrorTag<FRendererError>{}, Waited.Error() ), InOutStatus );
        return false;
    }
    return CompletePrevious( InOutStatus );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameLoop::RecordFrame ( const FRenderFrameInput &InFrame,
                                                                                     FRenderFrameStatus &InOutStatus ) noexcept
{
    RHI::IRHICommandList &CommandList = Resources.Channel.GetCommandList();
    LUMEN_TRY( CommandList.Begin() );
    Resources.GpuTimer.Begin( CommandList );
    InOutStatus.ActiveAntiAliasing = GetActiveAntiAliasing();
    if ( not Feature )
    {
        LUMEN_TRY( RecordContent( InFrame, InOutStatus ) );
    }
    LUMEN_TRY( RecordFeatures( InFrame, InOutStatus ) );
    if ( Resources.Readback )
    {
        LUMEN_TRY( Resources.Readback->RecordCopy( CommandList, InFrame.Texture, InFrame.Extent ) );
    }
    Resources.GpuTimer.End( CommandList );
    LUMEN_TRY( CommandList.End() );
    return {};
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

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameLoop::RecordContent ( const FRenderFrameInput &InFrame,
                                                                                       FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( InOutStatus.ActiveAntiAliasing != EAntiAliasingMethod::FXAA )
    {
        return RecordDefault( InFrame, InOutStatus );
    }

    LUMEN_EXPECT( Redirected, Resources.FxaaPass->Redirect( Device, InFrame ) );
    LUMEN_TRY( RecordDefault( Redirected, InOutStatus ) );
    LUMEN_TRY( Resources.FxaaPass->Record( Resources.Channel.GetCommandList(), InFrame, Settings.AntiAliasing.Fxaa ) );
    ++InOutStatus.DrawCallCount;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameLoop::RecordDefault ( const FRenderFrameInput &InFrame,
                                                                                       FRenderFrameStatus &InOutStatus ) noexcept
{
    RHI::IRHICommandList &CommandList = Resources.Channel.GetCommandList();
    if ( Resources.PathTracingPass )
    {
        LUMEN_EXPECT( Draws, Resources.PathTracingPass->Record( CommandList, Device, Resources.Channel.GetQueue(), InFrame,
                                                                Assets, Environment ) );
        InOutStatus.DrawCallCount += Draws;
        return {};
    }

    TSharedPtr<RHI::IRHITextureView> SceneDepth;
    if ( Resources.RasterPass )
    {
        LUMEN_EXPECT( Draws, Resources.RasterPass->Record( CommandList, Device, InFrame, Assets, Environment ) );
        InOutStatus.DrawCallCount += Draws;
        SceneDepth = Resources.RasterPass->GetSceneDepth();
    }
    if ( Resources.ForwardPass )
    {
        LUMEN_EXPECT( Draws, Resources.ForwardPass->Record( CommandList, Device, InFrame, Assets, SceneDepth ) );
        InOutStatus.DrawCallCount += Draws;
    }
    if ( Resources.RasterPass or Resources.ForwardPass )
    {
        return {};
    }

    SetRenderingTarget( ClearDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    LUMEN_TRY( CommandList.BeginRendering( ClearDesc ) );
    LUMEN_TRY( CommandList.EndRendering() );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameLoop::RecordFeatures ( const FRenderFrameInput &InFrame,
                                                                                        FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( not Feature and PostFeatures.IsEmpty() )
    {
        return {};
    }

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
    if ( Feature )
    {
        LUMEN_TRY( Feature->Record( Context ) );
    }
    if ( PostFeatures.IsEmpty() )
    {
        return {};
    }

    /**
     * INFO: The state the main content left the target in is known here but not yet committed (committed states
     *       move after submission), so it is stated explicitly: a main feature ends in Present, the default
     *       recorders in Common.
     */

    if ( FRenderTextureObject *const Target = AsOpaque<FRenderTextureObject>( Wrapped.first ) )
    {
        Target->CommittedState = Feature ? RHI::ERHIResourceState::Present : RHI::ERHIResourceState::Common;
    }
    return PostFeatures.Record( Context );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameLoop::SubmitFrame ( FRenderFrameStatus &InOutStatus ) noexcept
{
    TSharedPtr<RHI::IRHISemaphore> AcquireSemaphore;
    if ( Resources.Presenter )
    {
        AcquireSemaphore = Resources.Presenter->GetAcquireSemaphore();
    }
    LUMEN_EXPECT( Value, Resources.Channel.Submit( AcquireSemaphore ) );
    InOutStatus.LastSubmittedTimeline = Value;
    Resources.GpuTimer.Commit( Value );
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
        Feature->Commit( Value, InOutStatus );
    }
    if ( not PostFeatures.IsEmpty() )
    {
        PostFeatures.Commit( Value, InOutStatus );
    }
    if ( Feature or not PostFeatures.IsEmpty() )
    {
        Host.CommitStates();
    }
    const RHI::FRHIExpected Completion = Resources.Channel.WaitFor( Value, 0.0F );
    if ( not Completion )
    {
        if ( Completion.Error().Code == RHI::ERHIErrorCode::Timeout )
        {
            bFrameInFlight     = true;
            InOutStatus.Result = ERenderFrameResult::Enqueued;
            return {};
        }
        return MakeUnexpected( ConvertError( Internal::TErrorTag<FRendererError>{}, Completion.Error() ) );
    }
    InOutStatus.LastCompletedTimeline = Value;
    if ( InOutStatus.Result != ERenderFrameResult::SwapchainSuboptimal )
    {
        InOutStatus.Result = ERenderFrameResult::Completed;
    }
    MapReadback( InOutStatus );
    return {};
}

/* */

void Lumen::FRenderFrameLoop::PresentAcquired ( FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( not Resources.Presenter or not Resources.Presenter->HasAcquired() )
    {
        return;
    }
    if ( not CheckLogged( Resources.Presenter->Present( Resources.Channel.GetQueue() ), "Swapchain present", InOutStatus ) )
    {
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
        LastError.Emplace( std::move( Mapped ).Error() );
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
