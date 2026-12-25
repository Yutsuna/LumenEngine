/**
 * @file FrameExtensionTests.cpp
 * @brief Integration coverage for custom frame recording and commit-time state.
 */

#include <Integration/Frame/MinimalFrameExtension.hpp>
#include <Integration/Frame/NullSceneProbes.hpp>

#include <HAL/PlatformTime.hpp>
#include <Thread/Thread.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

using namespace Tests;

namespace
{

    class FFrameExtensionProbe final : public IRenderFeature
    {
    public:

        FRenderExtensionExpected Initialize ( IRenderFeatureHost LUMEN_UNUSED &InHost,
                                              const FRenderExtent3D &InExtent ) noexcept override
        {
            ++InitializeCount;
            Extent = InExtent;
            return {};
        }

        FRenderExtensionExpected Resize ( const FRenderExtent3D &InExtent ) noexcept override
        {
            ++ResizeCount;
            Extent = InExtent;
            return {};
        }

        FRenderExtensionExpected Record ( const FRenderFrameExtensionContext &InContext ) noexcept override
        {
            ++RecordCount;
            static_cast<void>( InContext );
            if ( bBlockFirstRecord and not bRecordBlocked )
            {
                bRecordBlocked = true;
                bRecordStarted.store( true, std::memory_order_release );
                const Float64 DeadlineSeconds = HAL::FPlatformTime::Seconds() + 10.0;
                while ( not bReleaseRecord.load( std::memory_order_acquire ) and HAL::FPlatformTime::Seconds() < DeadlineSeconds )
                {
                    FThread::Yield();
                }
            }
            if ( bFailRecord )
            {
                return MakeUnexpected( FRenderExtensionError{ ERenderExtensionErrorCode::RecordFailed,
                                                              FString( "Injected extension record failure." ) } );
            }
            return {};
        }

        void Commit ( const UInt64 InTimelineValue, FRenderFrameStatus &InOutStatus ) noexcept override
        {
            ++CommitCount;
            LastTimeline                    = InTimelineValue;
            InOutStatus.ExtensionFrameCount = CommitCount;
        }

        void ReleaseRecord () noexcept
        {
            bReleaseRecord.store( true, std::memory_order_release );
        }

        void WaitRecordStarted () noexcept
        {
            const Float64 DeadlineSeconds = HAL::FPlatformTime::Seconds() + 10.0;
            while ( not bRecordStarted.load( std::memory_order_acquire ) and HAL::FPlatformTime::Seconds() < DeadlineSeconds )
            {
                FThread::Yield();
            }
        }

        [[nodiscard]] Bool RecordWasStarted () const noexcept
        {
            return bRecordStarted.load( std::memory_order_acquire );
        }

        FRenderExtent3D Extent{};
        UInt64 InitializeCount = 0ULL;
        UInt64 ResizeCount     = 0ULL;
        UInt64 RecordCount     = 0ULL;
        UInt64 CommitCount     = 0ULL;
        UInt64 LastTimeline    = 0ULL;
        Bool bFailRecord       = false;
        Bool bBlockFirstRecord = false;

    private:

        Bool bRecordBlocked = false;
        TAtomic<Bool> bRecordStarted{ false };
        TAtomic<Bool> bReleaseRecord{ false };
    };

    [[nodiscard]] Bool PublishFrame ( FSceneExtractor &InExtractor ) noexcept
    {
        return InExtractor.Publish( { .WorldId = 91001ULL, .FrameIndex = 1ULL } ).HasValue();
    }

    LUMEN_INTEGRATION_TEST( FFrameExtension_Null, RecordsResizesAndCommitsAfterSubmission )
    {
        const TSharedRef<RHI::IRHIDevice> Device = MakeNullDevice();

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_TRUE( PublishFrame( Extractor ) );
        TSharedPtr<FFrameExtensionProbe> Extension = MakeShared<FFrameExtensionProbe>();
        FRenderer Renderer;
        FRendererDesc Desc = MakeNullDesc( Stream );
        Desc.Feature       = StaticCastSharedPtr<IRenderFeature>( Extension );
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, Device, Desc ) );
        RequestFrame( Renderer );
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestResize( { 32U, 16U, 1U } ) );
        RequestFrame( Renderer );
        Renderer.RequestStop();
        Renderer.Join();

        LUMEN_CHECK_EQ( Extension->InitializeCount, 1ULL );
        LUMEN_CHECK_EQ( Extension->ResizeCount, 1ULL );
        LUMEN_CHECK_EQ( Extension->Extent.Width, 32U );
        LUMEN_CHECK_EQ( Extension->Extent.Height, 16U );
        LUMEN_CHECK_EQ( Extension->RecordCount, 2ULL );
        LUMEN_CHECK_EQ( Extension->CommitCount, 2ULL );
        LUMEN_CHECK_TRUE( Extension->LastTimeline >= 2ULL );
        Renderer.SwapStatusBuffers();
        LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 2ULL );
    }

    LUMEN_INTEGRATION_TEST( FFrameExtension_Null, RecordFailureSkipsCommit )
    {
        const TSharedRef<RHI::IRHIDevice> Device = MakeNullDevice();

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_TRUE( PublishFrame( Extractor ) );
        TSharedPtr<FFrameExtensionProbe> Extension = MakeShared<FFrameExtensionProbe>();
        Extension->bFailRecord                     = true;
        FRenderer Renderer;
        FRendererDesc Desc = MakeNullDesc( Stream, 16U );
        Desc.Feature       = StaticCastSharedPtr<IRenderFeature>( Extension );
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, Device, Desc ) );
        RequestFrame( Renderer );
        /**
         * INFO: Shutdown publishes its own terminal result, so observe the record failure first.
         */
        WaitForStatus( Renderer, [] ( const FRenderFrameStatus &InStatus ) noexcept -> Bool
        {
            return InStatus.Result == ERenderFrameResult::RHIError;
        } );
        Renderer.RequestStop();
        Renderer.Join();

        LUMEN_CHECK_EQ( Extension->RecordCount, 1ULL );
        LUMEN_CHECK_EQ( Extension->CommitCount, 0ULL );
    }

    /**
     * INFO: Regression for resize storms (e.g. a maximize animation burst): intermediate extents queued
     *       while the render thread is busy must coalesce onto the latest extent, so exactly one rebuild
     *       happens at the final size instead of one per queued command.
     */
    LUMEN_INTEGRATION_TEST( FFrameExtension_Null, CoalescesRapidResizesToLatestExtent )
    {
        const TSharedRef<RHI::IRHIDevice> Device = MakeNullDevice();

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_TRUE( PublishFrame( Extractor ) );
        TSharedPtr<FFrameExtensionProbe> Extension = MakeShared<FFrameExtensionProbe>();
        Extension->bBlockFirstRecord               = true;
        FRenderer Renderer;
        FRendererDesc Desc = MakeNullDesc( Stream );
        Desc.Feature       = StaticCastSharedPtr<IRenderFeature>( Extension );
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, Device, Desc ) );

        /** INFO: Occupy the render thread inside the first Record, then queue a resize burst behind it. */
        RequestFrame( Renderer );
        Extension->WaitRecordStarted();
        LUMEN_CHECK_TRUE( Extension->RecordWasStarted() );
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestResize( { 32U, 16U, 1U } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestResize( { 48U, 24U, 1U } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestResize( { 16U, 8U, 1U } ) );
        RequestFrame( Renderer );
        Extension->ReleaseRecord();

        Renderer.RequestStop();
        Renderer.Join();

        LUMEN_CHECK_EQ( Extension->ResizeCount, 1ULL );
        LUMEN_CHECK_EQ( Extension->Extent.Width, 16U );
        LUMEN_CHECK_EQ( Extension->Extent.Height, 8U );
        LUMEN_CHECK_EQ( Extension->RecordCount, 2ULL );
        LUMEN_CHECK_EQ( Extension->CommitCount, 2ULL );
    }

    LUMEN_INTEGRATION_TEST( FFrameExtension_Null, DefaultResizeAndCommitAreNoOps )
    {
        const TSharedRef<RHI::IRHIDevice> Device = MakeNullDevice();

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_TRUE( PublishFrame( Extractor ) );
        TSharedPtr<FMinimalFrameExtension> Extension = MakeShared<FMinimalFrameExtension>();
        FRenderer Renderer;
        FRendererDesc Desc = MakeNullDesc( Stream );
        Desc.Feature       = StaticCastSharedPtr<IRenderFeature>( Extension );
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, Device, Desc ) );
        RequestFrame( Renderer );
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestResize( { 32U, 16U, 1U } ) );
        RequestFrame( Renderer );
        Renderer.RequestStop();
        Renderer.Join();

        LUMEN_CHECK_EQ( Extension->RecordCount, 2ULL );
    }

} // namespace

} // namespace Lumen
