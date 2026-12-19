/**
 * @file PostFeatureTests.cpp
 * @brief Integration coverage for ordered post features and the extended extension API.
 */

#include <Integration/Frame/PostFeatureProbes.hpp>
#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>

#include <HAL/PlatformTime.hpp>
#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <Device/RHIConformanceDeviceFactory.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    [[nodiscard]] FRendererDesc
    MakeDesc ( FRenderSnapshotStream &InStream, const ERendererBackend InBackend, const UInt32 InSize )
    {
        FRendererDesc Desc;
        Desc.SnapshotStream  = &InStream;
        Desc.Extent          = { InSize, InSize, 1U };
        Desc.Backend         = InBackend;
        Desc.CommandCapacity = 16ULL;
        Desc.ProxyCapacity   = 1ULL;
        Desc.AssetCapacity   = 1ULL;
        return Desc;
    }

    void RequestFrame ( FRenderer &InRenderer )
    {
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 2.0;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            if ( InRenderer.RequestRender( 1ULL ) )
            {
                return;
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        LUMEN_CHECK_MSG( false, "The post feature frame was never accepted" );
    }

    [[nodiscard]] FRenderPostFeature
    MakePost ( const FStringView InName, const Int32 InOrder, const TSharedPtr<IRenderFeature> &InFeature )
    {
        return { .Name = FString( InName ), .Order = InOrder, .Feature = InFeature };
    }

    LUMEN_INTEGRATION_TEST( FPostFeature_Null, StartFeaturesRecordInOrderAfterEveryFrame )
    {
        const auto Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice( false );
        LUMEN_CHECK_HAS_VALUE( Device );
        if ( not Device )
        {
            return;
        }

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId = 92001ULL, .FrameIndex = 1ULL } ) );

        TVector<Int32> Log;
        const TSharedPtr<FOrderProbePostFeature> Late   = MakeShared<FOrderProbePostFeature>( 3, Log );
        const TSharedPtr<FOrderProbePostFeature> Early  = MakeShared<FOrderProbePostFeature>( 1, Log );
        const TSharedPtr<FOrderProbePostFeature> Middle = MakeShared<FOrderProbePostFeature>( 2, Log );
        const TSharedPtr<FOrderProbePostFeature> Tied   = MakeShared<FOrderProbePostFeature>( 4, Log );

        FRendererDesc Desc = MakeDesc( Stream, ERendererBackend::Null, 16U );
        Desc.PostFeatures.push_back( MakePost( "Late", 30, StaticCastSharedPtr<IRenderFeature>( Late ) ) );
        Desc.PostFeatures.push_back( MakePost( "Early", 10, StaticCastSharedPtr<IRenderFeature>( Early ) ) );
        Desc.PostFeatures.push_back( MakePost( "Middle", 20, StaticCastSharedPtr<IRenderFeature>( Middle ) ) );
        Desc.PostFeatures.push_back( MakePost( "Tied", 20, StaticCastSharedPtr<IRenderFeature>( Tied ) ) );

        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *Device, Desc ) );
        RequestFrame( Renderer );
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestResize( { 8U, 8U, 1U } ) );
        RequestFrame( Renderer );
        Renderer.RequestStop();
        Renderer.Join();

        /** INFO: Ascending order; equal orders keep insertion order (Middle before Tied). */
        const TVector<Int32> Expected = { 1, 2, 4, 3, 1, 2, 4, 3 };
        LUMEN_CHECK_TRUE( Log == Expected );
        LUMEN_CHECK_EQ( Early->InitializeCount, 1ULL );
        LUMEN_CHECK_EQ( Early->ResizeCount, 1ULL );
        LUMEN_CHECK_EQ( Early->LastExtent.Width, 8U );
        LUMEN_CHECK_EQ( Early->CommitCount.load(), 2ULL );
    }

    LUMEN_INTEGRATION_TEST( FPostFeature_Null, RuntimeAddAndRemoveTakeEffectOnTheNextFrames )
    {
        const auto Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice( false );
        LUMEN_CHECK_HAS_VALUE( Device );
        if ( not Device )
        {
            return;
        }

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId = 92002ULL, .FrameIndex = 1ULL } ) );

        TVector<Int32> Log;
        const TSharedPtr<FOrderProbePostFeature> Base  = MakeShared<FOrderProbePostFeature>( 1, Log );
        const TSharedPtr<FOrderProbePostFeature> Added = MakeShared<FOrderProbePostFeature>( 2, Log );

        FRendererDesc Desc = MakeDesc( Stream, ERendererBackend::Null, 16U );
        Desc.PostFeatures.push_back( MakePost( "Base", 10, StaticCastSharedPtr<IRenderFeature>( Base ) ) );

        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *Device, Desc ) );
        LUMEN_CHECK_HAS_VALUE(
            Renderer.RequestAddPostFeature( MakePost( "Added", 5, StaticCastSharedPtr<IRenderFeature>( Added ) ) ) );
        RequestFrame( Renderer );

        /** INFO: The inbox drains wholesale at the head of a command, so the first frame must finish before the removal is
         * queued. */
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 2.0;
        while ( Base->CommitCount.load( std::memory_order_acquire ) < 1ULL and HAL::FPlatformTime::Seconds() < Deadline )
        {
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestRemovePostFeature( "Added" ) );
        RequestFrame( Renderer );
        Renderer.RequestStop();
        Renderer.Join();

        /** INFO: Frame one sees Added (order 5) before Base (order 10); frame two sees only Base. */
        const TVector<Int32> Expected = { 2, 1, 1 };
        FString Observed;
        for ( const Int32 Value : Log )
        {
            Observed += std::to_string( Value ) + " ";
        }
        LUMEN_CHECK_MSG( Log == Expected, Observed.c_str() );
        LUMEN_CHECK_EQ( Added->InitializeCount, 1ULL );
        LUMEN_CHECK_TRUE( Renderer.DrainAssetFailures().empty() );
    }

    LUMEN_INTEGRATION_TEST( FPostFeature_Null, DuplicateNameAndFailedInitializeAreReportedAndNotAdded )
    {
        const auto Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice( false );
        LUMEN_CHECK_HAS_VALUE( Device );
        if ( not Device )
        {
            return;
        }

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId = 92003ULL, .FrameIndex = 1ULL } ) );

        TVector<Int32> Log;
        const TSharedPtr<FOrderProbePostFeature> Base      = MakeShared<FOrderProbePostFeature>( 1, Log );
        const TSharedPtr<FOrderProbePostFeature> Duplicate = MakeShared<FOrderProbePostFeature>( 2, Log );
        const TSharedPtr<FOrderProbePostFeature> Failing   = MakeShared<FOrderProbePostFeature>( 3, Log );
        Failing->bFailInitialize                           = true;

        FRendererDesc Desc = MakeDesc( Stream, ERendererBackend::Null, 16U );
        Desc.PostFeatures.push_back( MakePost( "Base", 10, StaticCastSharedPtr<IRenderFeature>( Base ) ) );

        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *Device, Desc ) );
        LUMEN_CHECK_HAS_ERROR(
            Renderer.RequestAddPostFeature( MakePost( "", 0, StaticCastSharedPtr<IRenderFeature>( Duplicate ) ) ) );
        LUMEN_CHECK_HAS_ERROR( Renderer.RequestAddPostFeature( MakePost( "Null", 0, {} ) ) );
        LUMEN_CHECK_HAS_VALUE(
            Renderer.RequestAddPostFeature( MakePost( "Base", 0, StaticCastSharedPtr<IRenderFeature>( Duplicate ) ) ) );
        LUMEN_CHECK_HAS_VALUE(
            Renderer.RequestAddPostFeature( MakePost( "Failing", 0, StaticCastSharedPtr<IRenderFeature>( Failing ) ) ) );
        RequestFrame( Renderer );
        Renderer.RequestStop();
        Renderer.Join();

        const TVector<Int32> Expected = { 1 };
        LUMEN_CHECK_TRUE( Log == Expected );
        const TVector<FRenderAssetFailure> Failures = Renderer.DrainAssetFailures();
        LUMEN_CHECK_EQ( Failures.size(), 2ULL );
        if ( Failures.size() == 2ULL )
        {
            LUMEN_CHECK_TRUE( Failures[0].Kind == ERenderAssetKind::PostFeature );
            LUMEN_CHECK_TRUE( Failures[0].Message.find( "Base" ) != FString::npos );
            LUMEN_CHECK_TRUE( Failures[1].Message.find( "Failing" ) != FString::npos );
        }
    }

    LUMEN_INTEGRATION_TEST( FPostFeature_Null, RecordFailureNamesTheFeature )
    {
        const auto Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice( false );
        LUMEN_CHECK_HAS_VALUE( Device );
        if ( not Device )
        {
            return;
        }

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId = 92004ULL, .FrameIndex = 1ULL } ) );

        TVector<Int32> Log;
        const TSharedPtr<FOrderProbePostFeature> Broken = MakeShared<FOrderProbePostFeature>( 1, Log );
        Broken->bFailRecord                             = true;

        FRendererDesc Desc = MakeDesc( Stream, ERendererBackend::Null, 16U );
        Desc.PostFeatures.push_back( MakePost( "Broken", 0, StaticCastSharedPtr<IRenderFeature>( Broken ) ) );

        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *Device, Desc ) );
        RequestFrame( Renderer );
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 2.0;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            Renderer.SwapStatusBuffers();
            if ( Renderer.GetStatus().Result == ERenderFrameResult::RHIError )
            {
                break;
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        LUMEN_CHECK_EQ( Renderer.GetStatus().Result, ERenderFrameResult::RHIError );
        const TOptional<FRendererError> &Error = Renderer.GetLastError();
        LUMEN_CHECK_TRUE( Error.HasValue() );
        if ( Error )
        {
            LUMEN_CHECK_TRUE( Error->Message.find( "Broken" ) != FString::npos );
        }
        LUMEN_CHECK_EQ( Broken->CommitCount.load(), 0ULL );
        Renderer.RequestStop();
        Renderer.Join();
    }

    LUMEN_INTEGRATION_TEST( FPostFeature_Null, QuadFeatureRecordsEveryExtendedEncoderCall )
    {
        const auto Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice( false );
        LUMEN_CHECK_HAS_VALUE( Device );
        if ( not Device )
        {
            return;
        }

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId = 92005ULL, .FrameIndex = 1ULL } ) );

        const TSharedPtr<FQuadPostFeature> Quad = MakeShared<FQuadPostFeature>( ERenderShaderFormat::Null );
        FRendererDesc Desc                      = MakeDesc( Stream, ERendererBackend::Null, 16U );
        Desc.PostFeatures.push_back( MakePost( "Quad", 0, StaticCastSharedPtr<IRenderFeature>( Quad ) ) );

        FRenderer Renderer;
        const auto Started = StartWithTestDevice( Renderer, *Device, Desc );
        LUMEN_CHECK_MSG( Started.HasValue(), Started ? "" : Started.Error().Message.c_str() );
        RequestFrame( Renderer );
        RequestFrame( Renderer );
        Renderer.RequestStop();
        Renderer.Join();

        Renderer.SwapStatusBuffers();
        if ( const TOptional<FRendererError> &Error = Renderer.GetLastError() )
        {
            LUMEN_CHECK_MSG( false, Error->Message.c_str() );
        }
        LUMEN_CHECK_EQ( Quad->InitializeCount, 1ULL );
        LUMEN_CHECK_EQ( Quad->RecordCount, 2ULL );
    }

    LUMEN_INTEGRATION_TEST( FPostFeature_OpenGL, PremultipliedQuadIsBlendedAndScissoredOverTheClearedTarget )
    {
        const auto Module = RHIOpenGL::CreateRHIOpenGLModule();
        LUMEN_CHECK_HAS_VALUE( Module );
        const auto Device = ( *Module )->CreateDevice( RHI::FRHIDeviceDesc{} );
        LUMEN_CHECK_HAS_VALUE( Device );
        if ( not Device )
        {
            return;
        }

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId = 92006ULL, .FrameIndex = 1ULL } ) );

        const TSharedPtr<FQuadPostFeature> Quad = MakeShared<FQuadPostFeature>( ERenderShaderFormat::Source );
        FRendererDesc Desc                      = MakeDesc( Stream, ERendererBackend::OpenGL, 64U );
        Desc.Readback                           = { 64ULL * 64ULL * 4ULL };
        Desc.PostFeatures.push_back( MakePost( "Quad", 0, StaticCastSharedPtr<IRenderFeature>( Quad ) ) );

        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *Device, Desc ) );
        RequestFrame( Renderer );
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 3.0;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            Renderer.SwapStatusBuffers();
            if ( Renderer.GetStatus().ReadbackByteCount > 0ULL or Renderer.GetStatus().Result == ERenderFrameResult::RHIError )
            {
                break;
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        Renderer.RequestStop();
        Renderer.Join();
        if ( const TOptional<FRendererError> &Error = Renderer.GetLastError() )
        {
            LUMEN_CHECK_MSG( false, Error->Message.c_str() );
        }

        const auto Readback = Renderer.GetReadbackData();
        LUMEN_CHECK_HAS_VALUE( Readback );
        if ( not Readback )
        {
            return;
        }
        const auto Pixel = [&Readback] ( const USize InX, const USize InY, const USize InChannel ) -> UInt32
        {
            return static_cast<UInt32>( ( *Readback )[( InY * 64ULL + InX ) * 4ULL + InChannel] );
        };

        /** NOTE: Left half: two layers of half-covered red over black leave 0.75; right half stays at the clear colour. */
        LUMEN_CHECK_TRUE( Pixel( 16ULL, 32ULL, 0ULL ) >= 186U and Pixel( 16ULL, 32ULL, 0ULL ) <= 196U );
        LUMEN_CHECK_EQ( Pixel( 16ULL, 32ULL, 1ULL ), 0U );
        LUMEN_CHECK_EQ( Pixel( 48ULL, 32ULL, 0ULL ), 0U );
        LUMEN_CHECK_EQ( Pixel( 48ULL, 32ULL, 1ULL ), 0U );
    }

} // namespace

} // namespace Lumen
