/**
 * @file OpenGLPresentThreadTests.cpp
 * @brief Functional coverage of the thread that shows the images of a native window.
 */

#include <Core/CoreTypes.hpp>

#include <RHI/Module/IRHIModule.hpp>
#include <RHI/Module/RHIAdapterInfo.hpp>

#include <RHIOpenGL/Device/OpenGLContext.hpp>
#include <RHIOpenGL/Device/OpenGLDeviceContext.hpp>
#include <RHIOpenGL/Presentation/OpenGLPresentThread.hpp>
#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <Templates/Array.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    using namespace RHI;

    constexpr FRHIExtent3D ImageExtent{ 32U, 32U, 1U };

    /** @brief Creates a standalone executor without going through an IRHIDevice. */
    TSharedRef<RHIOpenGL::FOpenGLContext> MakePresentExecutor ()
    {
        const TExpected<TSharedRef<IRHIModule>, FRHIError> Module = RHIOpenGL::CreateRHIOpenGLModule();
        LUMEN_CHECK_TRUE( Module.HasValue() );
        const TExpected<TVector<FRHIAdapterInfo>, FRHIError> Adapters = ( *Module )->EnumerateAdapters();
        LUMEN_CHECK_TRUE( Adapters.HasValue() );
        LUMEN_CHECK_FALSE( Adapters->empty() );
        const TExpected<TSharedRef<RHIOpenGL::FOpenGLDeviceContext>, FRHIError> DeviceContext =
            RHIOpenGL::FOpenGLDeviceContext::Create( Adapters->front(), false, nullptr );
        LUMEN_CHECK_TRUE( DeviceContext.HasValue() );
        return ( *DeviceContext )->GetExecutor();
    }

    /**
     * @brief Presentation thread on the hidden window of the headless context.
     * @return Null where the platform cannot share a context: the swapchain then presents from the executor.
     */
    TSharedPtr<RHIOpenGL::FOpenGLPresentThread>
    MakeHiddenPresentThread ( const TSharedRef<RHIOpenGL::FOpenGLContext> &InExecutor )
    {
        using FGetCurrentSurface = UPtr ( * )();

        UPtr Surface = 0U;
        LUMEN_CHECK_TRUE( InExecutor
                              ->ExecuteOnGLThread( [&InExecutor, &Surface] () noexcept
        {
            const TOptional<UPtr> Procedure = InExecutor->GetNativeContext().ResolveProcedure( "wglGetCurrentDC" );
            Surface                         = Procedure ? reinterpret_cast<FGetCurrentSurface>( *Procedure )() : 0U;
        } ).HasValue() );

        const TExpected<TSharedPtr<RHIOpenGL::FOpenGLPresentThread>, FRHIError> Created =
            RHIOpenGL::FOpenGLPresentThread::Create( InExecutor, Surface );
        if ( not Created )
        {
            LUMEN_CHECK_EQ( Created.Error().Code, ERHIErrorCode::Unsupported );
            return {};
        }
        return *Created;
    }

    /** @brief Request for an image, behind the commands the executor recorded so far. */
    RHIOpenGL::FOpenGLPresentRequest MakeRequest ( const TSharedRef<RHIOpenGL::FOpenGLContext> &InExecutor,
                                                   const RHIOpenGL::GLuint InTexture )
    {
        RHIOpenGL::FOpenGLPresentRequest Request{
            .Texture = InTexture, .Extent = ImageExtent, .SwapInterval = 0, .Drawn = nullptr };
        LUMEN_CHECK_TRUE( InExecutor
                              ->ExecuteOnGLThread( [&InExecutor, &Request] () noexcept
        {
            Request.Drawn = InExecutor->GetDispatch().FenceSync( RHIOpenGL::GlSyncGpuCommandsComplete, 0U );
            InExecutor->GetDispatch().Flush();
        } ).HasValue() );
        return Request;
    }

    /** @brief Two images to show in turn. */
    TArray<RHIOpenGL::GLuint, 2ULL> MakeImages ( const TSharedRef<RHIOpenGL::FOpenGLContext> &InExecutor )
    {
        TArray<RHIOpenGL::GLuint, 2ULL> Images{};
        LUMEN_CHECK_TRUE( InExecutor
                              ->ExecuteOnGLThread( [&InExecutor, &Images] () noexcept
        {
            const RHIOpenGL::FGLDispatchTable &Dispatch = InExecutor->GetDispatch();
            Dispatch.CreateTextures( RHIOpenGL::GlTexture2D, static_cast<RHIOpenGL::GLsizei>( Images.size() ), Images.data() );
            for ( const RHIOpenGL::GLuint Image : Images )
            {
                Dispatch.TextureStorage2D( Image, 1, RHIOpenGL::GlRgba8, static_cast<RHIOpenGL::GLsizei>( ImageExtent.Width ),
                                           static_cast<RHIOpenGL::GLsizei>( ImageExtent.Height ) );
            }
        } ).HasValue() );
        return Images;
    }

    LUMEN_TEST( OpenGLPresentThread, ReleasesEveryImageItShows )
    {
        constexpr UInt32 FrameCount = 30U;

        const TSharedRef<RHIOpenGL::FOpenGLContext> Executor      = MakePresentExecutor();
        const TSharedPtr<RHIOpenGL::FOpenGLPresentThread> Present = MakeHiddenPresentThread( Executor );
        if ( not Present )
        {
            return;
        }
        const TArray<RHIOpenGL::GLuint, 2ULL> Images = MakeImages( Executor );
        for ( UInt32 Frame = 0U; Frame < FrameCount; ++Frame )
        {
            const RHIOpenGL::GLuint Image = Images[Frame % Images.size()];
            while ( Present->IsQueued( Image ) )
            {
                LUMEN_CHECK_TRUE( Present->WaitForRelease().HasValue() );
            }
            LUMEN_CHECK_TRUE( Present->Post( MakeRequest( Executor, Image ) ).HasValue() );
        }
        LUMEN_CHECK_TRUE( Present->WaitIdle().HasValue() );
        LUMEN_CHECK_FALSE( Present->IsQueued( Images[0] ) );
        LUMEN_CHECK_FALSE( Present->IsQueued( Images[1] ) );
        LUMEN_CHECK_TRUE( Present->WaitForRelease().HasValue() );
    }

    LUMEN_TEST( OpenGLPresentThread, ReportsAFailureOnceThenGoesOn )
    {
        constexpr RHIOpenGL::GLuint MissingImage = 0xFFFFU;

        const TSharedRef<RHIOpenGL::FOpenGLContext> Executor      = MakePresentExecutor();
        const TSharedPtr<RHIOpenGL::FOpenGLPresentThread> Present = MakeHiddenPresentThread( Executor );
        if ( not Present )
        {
            return;
        }
        const TArray<RHIOpenGL::GLuint, 2ULL> Images = MakeImages( Executor );
        LUMEN_CHECK_TRUE( Present->Post( MakeRequest( Executor, MissingImage ) ).HasValue() );
        const FRHIExpected Failed = Present->WaitIdle();
        LUMEN_CHECK_HAS_ERROR( Failed );
        LUMEN_CHECK_EQ( Failed.Error().Code, ERHIErrorCode::BackendFailure );
        LUMEN_CHECK_FALSE( Present->IsQueued( MissingImage ) );

        LUMEN_CHECK_TRUE( Present->WaitIdle().HasValue() );
        LUMEN_CHECK_TRUE( Present->Post( MakeRequest( Executor, Images[0] ) ).HasValue() );
        LUMEN_CHECK_TRUE( Present->WaitIdle().HasValue() );
    }

    LUMEN_TEST( OpenGLPresentThread, StopsWithImagesStillQueued )
    {
        const TSharedRef<RHIOpenGL::FOpenGLContext> Executor = MakePresentExecutor();
        TSharedPtr<RHIOpenGL::FOpenGLPresentThread> Present  = MakeHiddenPresentThread( Executor );
        if ( not Present )
        {
            return;
        }
        const TArray<RHIOpenGL::GLuint, 2ULL> Images = MakeImages( Executor );
        for ( const RHIOpenGL::GLuint Image : Images )
        {
            LUMEN_CHECK_TRUE( Present->Post( MakeRequest( Executor, Image ) ).HasValue() );
        }
        Present.Reset();
        LUMEN_CHECK_TRUE( Executor
                              ->ExecuteOnGLThread( [] () noexcept
        {
        } ).HasValue() );
    }

} // namespace

} // namespace Lumen
