/**
 * @file PathTracingOpenGLTests.cpp
 * @brief Headless OpenGL 64x64 radiometric and robustness tests for the path tracing pass.
 */

#include <Integration/Frame/OpenGLSceneSession.hpp>
#include <Integration/Frame/PostFeatureProbes.hpp>

#include <Renderer/PathTracing/PathTracingConstants.hpp>

#include <HAL/PlatformTime.hpp>
#include <Maths/Scalar.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

using namespace Tests;

/* */

namespace
{

    /** @brief Variance of the displayed luminance over the central quarter of the image. */
    [[nodiscard]] Float32 ComputeCenterVariance ( const TSpan<const Byte> InReadback ) noexcept
    {
        constexpr UInt32 First      = TestExtentSize / 4U;
        constexpr UInt32 Last       = First + TestExtentSize / 2U;
        constexpr Float32 PixelArea = static_cast<Float32>( ( Last - First ) * ( Last - First ) );

        Float32 Mean       = 0.0F;
        Float32 SquareMean = 0.0F;
        for ( UInt32 Y = First; Y < Last; ++Y )
        {
            for ( UInt32 X = First; X < Last; ++X )
            {
                const Float32 Luma = Luminance( ReadPixelRgb( InReadback, X, Y ) );
                Mean += Luma / PixelArea;
                SquareMean += Luma * Luma / PixelArea;
            }
        }
        return Maths::Max( SquareMean - Mean * Mean, 0.0F );
    }

    /** @brief A white floor that fills the view, under the default daylight. */
    [[nodiscard]] FScene MakeDaylitFloorScene ()
    {
        FScene Scene;
        Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeMatteSurface( Maths::FVec3f{ 0.85F } ) } );
        Scene.Camera.Emplace(
            FSceneCamera{ .Position = { 0.0F, 3.0F, 3.6F }, .Target = { 0.0F, 0.0F, 0.2F }, .FieldOfView = 50.0F } );
        Scene.UniformSky.Reset();
        return Scene;
    }

    /** @brief A floor seen from above under a cloudy sky without a sun: the light comes from everywhere, so it is noisy. */
    [[nodiscard]] FScene MakeCloudySkyScene ()
    {
        FScene Scene;
        Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = MakeMatteSurface( Maths::FVec3f{ 0.85F } ) } );
        Scene.Camera.Emplace( FSceneCamera{ .Position = { 0.0F, 2.0F, 0.0F } } );
        Scene.Environment               = MakeDarkEnvironment();
        Scene.Environment.CloudCoverage = 0.6F;
        Scene.UniformSky.Reset();
        return Scene;
    }

    /**
     * @brief Starts on one technique, switches to the other on the real OpenGL device and returns the last image.
     * @details The session has no raster programs, so its raster image is the flat color of the forward pass: a white floor
     *          fills the view in both techniques, and only path tracing lights it.
     */
    [[nodiscard]] TVector<Byte> RunOpenGLTechniqueSwitch ( const ERenderTechnique InStart, const ERenderTechnique InTarget )
    {
        FRendererDesc Desc      = MakeSessionDesc( InStart, { .PathTracing = { .MaxBounces = 2U, .TargetSamples = 0U } } );
        Desc.Shaders            = MakeTriangleShaders();
        Desc.RasterShaders      = {};
        Desc.PathTracingShaders = GetPathTracingShaders();
        Desc.AllowedTechniques  = ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing;

        FSceneSession Session( MakeDaylitFloorScene(), Desc );
        Session.RenderFrames( 3ULL );
        LUMEN_CHECK_EQ( Session.GetStatus().Technique, InStart );

        LUMEN_CHECK_HAS_VALUE( Session.GetRenderer().RequestTechnique( InTarget ) );
        Session.RenderFrames( 6ULL );
        LUMEN_CHECK_EQ( Session.GetStatus().Technique, InTarget );
        return Session.Finish();
    }

    /**
     * @struct FPostFeaturePathTracingRun
     * @brief A fixed number of samples accumulated under a post feature that covers the left half of the image, or without it.
     */
    struct FPostFeaturePathTracingRun final
    {
        TVector<Byte> Readback;
        UInt64 SampleCount     = 0ULL;
        UInt64 PostRecordCount = 0ULL;
    };

    [[nodiscard]] FPostFeaturePathTracingRun RunPathTracingUnderPostFeature ( const Bool bInWithPostFeature )
    {
        constexpr UInt32 SampleTarget           = 64U;
        const TSharedPtr<FQuadPostFeature> Quad = MakeShared<FQuadPostFeature>( ERenderShaderFormat::Source );
        FRendererDesc Desc = MakeSessionDesc( ERenderTechnique::PathTracing,
                                              { .PathTracing = { .MaxBounces = 2U, .TargetSamples = SampleTarget } } );
        if ( bInWithPostFeature )
        {
            Desc.PostFeatures.push_back( { .Name = "Quad", .Order = 0, .Feature = StaticCastSharedPtr<IRenderFeature>( Quad ) } );
        }

        FSceneSession Session( MakeDaylitFloorScene(), Desc );
        Session.RenderSamples( SampleTarget );
        const UInt64 Samples = Session.GetStatus().ExtensionFrameCount;
        return { Session.Finish(), Samples, Quad->RecordCount };
    }

} // namespace

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, SphereCastsDarkerShadowOnSunlitFloor )
{
    FScene Scene = MakeDaylitFloorScene();
    Scene.Objects.push_back( { .Mesh     = MakeSphereMesh( 0.7F ),
                               .Position = { 0.0F, 1.1F, 0.0F },
                               .Surface  = MakeMatteSurface( { 0.8F, 0.2F, 0.2F }, 0.8F ) } );
    Scene.Environment = MakeSunEnvironment( { 0.0F, 1.0F, 0.0F }, Maths::FVec3f{ 4.0F } );
    Scene.UniformSky.Emplace( Maths::FVec3f{ 0.02F } );

    const TVector<Byte> Image = RenderPathTracedScene( Scene, { .MaxBounces = 4U, .TargetSamples = 16U } );

    /**
     * INFO: The rows go from the bottom of the image up. The sun is directly overhead, so the shadowed floor is the dark
     *       region under the sphere (rows 25 to 40). The sphere also bounces light there, so the darkest sample of a central
     *       patch is compared, and not one hand-picked pixel, with the sunlit floor far on either side.
     */
    Float32 ShadowLuma = 1.0F;
    for ( UInt32 Row = 25U; Row <= 40U; ++Row )
    {
        for ( UInt32 Column = 24U; Column <= 40U; Column += 2U )
        {
            ShadowLuma = Maths::Min( ShadowLuma, Luminance( ReadPixelRgb( Image, Column, Row ) ) );
        }
    }
    LUMEN_CHECK_TRUE( ShadowLuma < Luminance( ReadPixelRgb( Image, 6U, 45U ) ) * 0.5F );
    LUMEN_CHECK_TRUE( ShadowLuma < Luminance( ReadPixelRgb( Image, 58U, 45U ) ) * 0.5F );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, VarianceDecaysAcrossAccumulatedSamples )
{
    /**
     * INFO: The denoiser is off: this measures the Monte Carlo variance of the accumulated estimator itself, which a spatial
     *       filter would hide behind the image's own signal variance. The sample target freezes the accumulation, so the
     *       requests still queued when it is reached show the same image.
     */
    const auto MeasureVarianceAt = [] ( const UInt32 InSamples ) -> Float32
    {
        return ComputeCenterVariance(
            RenderPathTracedScene( MakeCloudySkyScene(), { .MaxBounces = 2U, .TargetSamples = InSamples, .bDenoise = false } ) );
    };

    const Float32 VarianceAtOne  = MeasureVarianceAt( 1U );
    const Float32 VarianceAtMany = MeasureVarianceAt( 24U );
    LUMEN_CHECK_TRUE( VarianceAtOne > 0.0F );
    LUMEN_CHECK_TRUE( VarianceAtMany < VarianceAtOne * 0.25F );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, MovingCameraKeepsTheSamplesOfWhatItSees )
{
    /**
     * INFO: The camera glides over the floor. Losing the history on the way shows as the noise of a single sample: the mean
     *       of the image, which every other test measures, would not change.
     */
    constexpr Float32 StepPerFrame = 0.003F;
    const auto CameraAt            = [] ( const UInt64 InFrame ) noexcept -> FSceneCamera
    {
        const Float32 Offset = StepPerFrame * static_cast<Float32>( InFrame );
        return { .Position = { Offset, 2.0F, 0.0F }, .Target = { Offset, 0.0F, 0.01F } };
    };

    const auto MeasureVarianceAfter = [&CameraAt] ( const UInt64 InFrameCount ) -> Float32
    {
        FScene Scene = MakeCloudySkyScene();
        Scene.Camera.Emplace( CameraAt( 1ULL ) );
        FSceneSession Session(
            Scene, MakeSessionDesc( ERenderTechnique::PathTracing,
                                    { .PathTracing = { .MaxBounces = 2U, .TargetSamples = 0U, .bDenoise = false } } ) );

        /**
         * INFO: Each frame is requested once, while the GPU still draws the one before: the render thread has to keep the
         *       request, and to end the last frame, with nothing else to wake it up. A repeated request would also
         *       render the last view twice, and let a still camera hide what the moving one lost.
         */
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + SampleWaitTimeoutSeconds;
        UInt64 Requested       = 0ULL;
        Bool bDone             = false;
        while ( not bDone and HAL::FPlatformTime::Seconds() < Deadline )
        {
            const FRenderFrameStatus &Status = Session.GetStatus();
            if ( Status.LastConsumedFrame >= Requested and Requested < InFrameCount )
            {
                ++Requested;
                Session.MoveCamera( CameraAt( Requested ) );
                LUMEN_CHECK_HAS_VALUE( Session.GetRenderer().RequestRender( Requested ) );
            }
            bDone = Status.LastConsumedFrame >= InFrameCount and Status.LastCompletedTimeline == Status.LastSubmittedTimeline;
            HAL::FPlatformTime::Sleep( 0.0005 );
        }
        LUMEN_CHECK_MSG( bDone, "A frame was lost, or never ended, without a second request." );
        return ComputeCenterVariance( Session.Finish() );
    };

    const Float32 VarianceAtOne  = MeasureVarianceAfter( 1ULL );
    const Float32 VarianceInMove = MeasureVarianceAfter( 97ULL );
    LUMEN_CHECK_TRUE( VarianceAtOne > 0.0F );
    LUMEN_CHECK_TRUE( VarianceInMove < VarianceAtOne * 0.25F );
}

namespace
{

    /**
     * @struct FSettingsRun
     * @brief One session showing a sun-lit floor with a sphere on it and a lamp above, whose settings change on the way.
     */
    struct FSettingsRun final
    {
        FRenderSettings Start;             /**< Settings the session starts with. */
        TOptional<FRenderSettings> Live{}; /**< Settings requested once the image reached its target. */
        Bool bMoveCamera    = false;       /**< Moves the camera a little once the target is reached, after Live. */
        UInt64 SampleCount  = 0ULL;        /**< Samples of the image when the session ended. */
        UInt64 TracedFrames = 0ULL;        /**< Frames rendered until the first target was reached. */

        /** @brief Renders until the image reached its target again after each change, and returns the last one. */
        [[nodiscard]] TVector<Byte> Render ();
    };

    TVector<Byte> FSettingsRun::Render ()
    {
        FSceneCamera Camera{ .Position = { 0.0F, 2.0F, 3.6F }, .Target = { 0.0F, 0.3F, 0.0F }, .FieldOfView = 45.0F };
        const TOptional<FSurfaceDesc> Gray = MakeMatteSurface( Maths::FVec3f{ 0.7F } );
        const TOptional<FSurfaceDesc> Lamp{
            FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.0F }, .Emission = Maths::FVec3f{ 1.0F }, .EmissionStrength = 2.0F } };

        FScene Scene;
        Scene.Camera.Emplace( Camera );
        Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 10.0F ), .Surface = Gray } );
        Scene.Objects.push_back( { .Mesh = MakeSphereMesh( 0.5F ), .Position = { -0.4F, 0.5F, 0.0F }, .Surface = Gray } );
        Scene.Objects.push_back( { .Mesh = MakeSphereMesh( 0.5F ), .Position = { 1.4F, 1.6F, 0.0F }, .Surface = Lamp } );
        Scene.Environment = MakeSunEnvironment( { -0.4F, 0.8F, 0.3F }, Maths::FVec3f{ 0.8F } );
        Scene.UniformSky.Emplace( Maths::FVec3f{ 0.02F } );
        FSceneSession Session( Scene, MakeSessionDesc( ERenderTechnique::PathTracing, Start ) );

        /**
         * INFO: The tracing stops at the target, so the frames rendered past it change nothing. They are what tells a change
         *       that was taken into account from one still waiting for the next frame.
         */
        const auto RenderToTarget = [this, &Session] ( const FPathTracingDesc &InSettings )
        {
            const UInt64 Target          = InSettings.TargetSamples;
            const UInt64 FramesPerSample = InSettings.bInterleave ? PathTracing::SlotCount : 1ULL;
            const UInt64 LastWanted      = Session.GetStatus().RenderedFrameCount + FramesPerSample * Target + 8ULL;
            Session.Pump( [this, Target, LastWanted] ( const FRenderFrameStatus &InStatus ) noexcept -> Bool
            {
                SampleCount         = InStatus.ExtensionFrameCount;
                const Bool bReached = SampleCount >= Target;
                if ( TracedFrames == 0ULL and bReached )
                {
                    TracedFrames = InStatus.RenderedFrameCount;
                }
                return bReached and InStatus.RenderedFrameCount >= LastWanted;
            } );
        };
        RenderToTarget( Start.PathTracing );
        if ( Live )
        {
            LUMEN_CHECK_HAS_VALUE( Session.GetRenderer().RequestSettings( *Live ) );
            RenderToTarget( Live->PathTracing );
        }
        if ( bMoveCamera )
        {
            Camera.Position.X = 0.1F;
            Session.MoveCamera( Camera );
            RenderToTarget( Live ? Live->PathTracing : Start.PathTracing );
        }
        return Session.Finish();
    }

    /** @brief Mean displayed luminance of an image. */
    [[nodiscard]] Float32 ComputeMeanLuminance ( const TVector<Byte> &InImage ) noexcept
    {
        Float32 Sum = 0.0F;
        for ( UInt32 Pixel = 0U; Pixel < TestExtentSize * TestExtentSize; ++Pixel )
        {
            Sum += Luminance( ReadPixelRgb( InImage, Pixel % TestExtentSize, Pixel / TestExtentSize ) );
        }
        return Sum / static_cast<Float32>( TestExtentSize * TestExtentSize );
    }

    /** @brief Mean difference between the displayed luminance of the same pixel in two images. */
    [[nodiscard]] Float32 ComputeMeanDifference ( const TVector<Byte> &InImageA, const TVector<Byte> &InImageB ) noexcept
    {
        Float32 Sum = 0.0F;
        for ( UInt32 Pixel = 0U; Pixel < TestExtentSize * TestExtentSize; ++Pixel )
        {
            const UInt32 Column = Pixel % TestExtentSize;
            const UInt32 Row    = Pixel / TestExtentSize;
            Sum += Maths::Abs( Luminance( ReadPixelRgb( InImageA, Column, Row ) ) -
                               Luminance( ReadPixelRgb( InImageB, Column, Row ) ) );
        }
        return Sum / static_cast<Float32>( TestExtentSize * TestExtentSize );
    }

} // namespace

LUMEN_INTEGRATION_TEST( FRenderSettings_OpenGL, LightSamplingChangesTheNoiseAndNotTheImage )
{
    constexpr UInt32 SampleTarget = 128U;
    const auto RenderWith         = [] ( const FPathTracingLightSettings &InLight ) -> TVector<Byte>
    {
        return FSettingsRun{ .Start = { .PathTracing = { .MaxBounces    = 2U,
                                                         .TargetSamples = SampleTarget,
                                                         .bDenoise      = false,
                                                         .bInterleave   = false,
                                                         .Light         = InLight } } }
            .Render();
    };
    const TVector<Byte> Reference = RenderWith( {} );
    const Float32 Expected        = ComputeMeanLuminance( Reference );
    LUMEN_CHECK_TRUE( Expected > 0.1F and Expected < 0.9F );
    for ( const FPathTracingLightSettings &Light : { FPathTracingLightSettings{ .SunShare = 0.2F, .Candidates = 16U },
                                                     FPathTracingLightSettings{ .SunShare = 0.85F, .Candidates = 1U } } )
    {
        const TVector<Byte> Image = RenderWith( Light );
        LUMEN_CHECK_TRUE( Image != Reference );
        LUMEN_CHECK_TRUE( Maths::Abs( ComputeMeanLuminance( Image ) - Expected ) < 0.005F );
        LUMEN_CHECK_TRUE( ComputeMeanDifference( Image, Reference ) < 0.02F );
    }
}

LUMEN_INTEGRATION_TEST( FRenderSettings_OpenGL, TracingEveryPixelEachFrameShowsTheSameImageSooner )
{
    for ( const Bool bDenoise : { false, true } )
    {
        FSettingsRun Interleaved{ .Start = { .PathTracing = { .MaxBounces = 2U, .TargetSamples = 48U, .bDenoise = bDenoise } },
                                  .bMoveCamera = true };
        FSettingsRun EveryPixel                  = Interleaved;
        EveryPixel.Start.PathTracing.bInterleave = false;

        const TVector<Byte> Expected = Interleaved.Render();
        const TVector<Byte> Image    = EveryPixel.Render();
        LUMEN_CHECK_EQ( EveryPixel.SampleCount, 48ULL );
        LUMEN_CHECK_TRUE( EveryPixel.TracedFrames * 3ULL < Interleaved.TracedFrames );
        LUMEN_CHECK_TRUE( Maths::Abs( ComputeMeanLuminance( Image ) - ComputeMeanLuminance( Expected ) ) < 0.005F );
        LUMEN_CHECK_TRUE( ComputeMeanDifference( Image, Expected ) < 0.02F );
    }
}

LUMEN_INTEGRATION_TEST( FRenderSettings_OpenGL, SettingsChangedLiveGiveTheImageOfASessionStartedWithThem )
{
    constexpr FRenderSettings Base{ .PathTracing = { .MaxBounces = 2U, .TargetSamples = 32U } };
    const TVector<Byte> Before = FSettingsRun{ .Start = Base }.Render();

    /**
     * INFO: The exposure applies to the finished image: not a sample is traced again, and not a byte differs.
     */
    FRenderSettings Exposed  = Base;
    Exposed.Image.Exposure   = 2.0F;
    const TVector<Byte> Live = FSettingsRun{ .Start = Base, .Live = TOptional<FRenderSettings>{ Exposed } }.Render();
    LUMEN_CHECK_TRUE( Live == FSettingsRun{ .Start = Exposed }.Render() );
    LUMEN_CHECK_TRUE( ComputeMeanLuminance( Live ) > ComputeMeanLuminance( Before ) + 0.05F );

    /**
     * INFO: These trace new samples: the images agree without being the same.
     */
    FRenderSettings Smaller              = Base;
    Smaller.Image.RenderScale            = 0.5F;
    FRenderSettings Unfiltered           = Base;
    Unfiltered.PathTracing.bDenoise      = false;
    FRenderSettings Narrow               = Base;
    Narrow.PathTracing.Denoise.PassCount = 2U;
    for ( const FRenderSettings &Settings : { Smaller, Unfiltered, Narrow } )
    {
        const TVector<Byte> Changed = FSettingsRun{ .Start = Base, .Live = TOptional<FRenderSettings>{ Settings } }.Render();
        const TVector<Byte> Started = FSettingsRun{ .Start = Settings }.Render();
        LUMEN_CHECK_TRUE( Changed != Before );
        LUMEN_CHECK_TRUE( ComputeMeanDifference( Changed, Started ) < 0.02F );
        LUMEN_CHECK_TRUE( Maths::Abs( ComputeMeanLuminance( Changed ) - ComputeMeanLuminance( Started ) ) < 0.005F );
    }
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, WhiteFurnaceConvergesToUniformSky )
{
    constexpr Maths::FVec3f UniformSky{ 0.5F };

    FScene Scene;
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = MakeMatteSurface( Maths::FVec3f{ 1.0F } ) } );
    Scene.Environment = MakeDarkEnvironment();
    Scene.UniformSky.Emplace( UniformSky );

    CheckNear( ReadCenter( RenderPathTracedScene( Scene, { .MaxBounces = 4U, .TargetSamples = 16U } ) ),
               ExpectedDisplayColor( UniformSky ), 0.05F );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, AnalyticLambertMatchesSunIrradiance )
{
    constexpr Maths::FVec3f Albedo{ 0.6F, 0.4F, 0.2F };
    constexpr Maths::FVec3f SunIrradiance{ 2.0F };

    FScene Scene;
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = MakeMatteSurface( Albedo ) } );
    Scene.Environment = MakeSunEnvironment( { 0.0F, 1.0F, 0.0F }, SunIrradiance );

    CheckNear( ReadCenter( RenderPathTracedScene( Scene, { .MaxBounces = 4U, .TargetSamples = 16U } ) ),
               ExpectedDisplayColor( ( Albedo * SunIrradiance ) * ( 1.0F / Maths::Pi<Float32> )), 0.04F );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, MirrorSphereReflectsSunDisc )
{
    const TVector<Byte> Image = RenderPathTracedScene( MakeMirrorSphereScene(), { .MaxBounces = 4U, .TargetSamples = 8U } );
    LUMEN_CHECK_TRUE( Luminance( ReadCenter( Image ) ) > 0.7F );
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( Image, 2U, 2U ) ) < 0.02F );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, DegenerateTriangleProducesNoNaNOrCrash )
{
    /**
     * INFO: Combines valid background geometry, a zero-area collinear needle and a tiny sliver whose
     *       Moller-Trumbore determinant falls below the shader determinant floor.
     */
    const FSimpleMeshData Mesh{
        .Positions =
            {
                Maths::FVec3f{ -4.0F, -4.0F, -2.0F },
                Maths::FVec3f{ 4.0F, -4.0F, -2.0F },
                Maths::FVec3f{ 4.0F, 4.0F, -2.0F },
                Maths::FVec3f{ -4.0F, 4.0F, -2.0F },
                Maths::FVec3f{ 0.0F, 0.0F, 0.0F },
                Maths::FVec3f{ 1.0F, 0.0F, 0.0F },
                Maths::FVec3f{ 2.0F, 0.0F, 0.0F },
                Maths::FVec3f{ 0.0F, 1.0e-8F, 0.0F },
            },
        .Normals = {},
        .Indices = { 0U, 1U, 2U, 0U, 2U, 3U, 4U, 5U, 6U, 4U, 5U, 7U },
    };

    FScene Scene;
    Scene.Objects.push_back( { .Mesh = Mesh, .Surface = MakeMatteSurface( { 0.6F, 0.8F, 0.6F }, 0.8F ) } );
    Scene.Camera.Emplace(
        FSceneCamera{ .Position = { 0.0F, 0.0F, 4.0F }, .Target = Maths::FVec3f{ 0.0F }, .FieldOfView = 55.0F } );
    Scene.UniformSky.Reset();

    const TVector<Byte> Image = RenderPathTracedScene( Scene, { .MaxBounces = 4U, .TargetSamples = 4U } );
    LUMEN_CHECK_TRUE( Luminance( ReadCenter( Image ) ) > 0.05F );
}

LUMEN_INTEGRATION_TEST( FTechniqueSwitch_OpenGL, RasterToPathTracingReplacesFlatForwardColorWithLighting )
{
    const TVector<Byte> Image = RunOpenGLTechniqueSwitch( ERenderTechnique::Raster, ERenderTechnique::PathTracing );

    /**
     * INFO: The forward program paints the white floor at exactly (1,1,1); the lit, tonemapped path traced
     *       floor is bright but never that saturated, which tells the two techniques apart on real pixels.
     */
    const Maths::FVec3f Center = ReadCenter( Image );
    LUMEN_CHECK_TRUE( Luminance( Center ) > 0.02F );
    LUMEN_CHECK_TRUE( Maths::Min( Center.X, Maths::Min( Center.Y, Center.Z ) ) < 0.995F );
}

LUMEN_INTEGRATION_TEST( FTechniqueSwitch_OpenGL, PathTracingToRasterRestoresTheForwardPass )
{
    const Maths::FVec3f Center =
        ReadCenter( RunOpenGLTechniqueSwitch( ERenderTechnique::PathTracing, ERenderTechnique::Raster ) );
    LUMEN_CHECK_TRUE( Maths::Min( Center.X, Maths::Min( Center.Y, Center.Z ) ) > 0.995F );
}

LUMEN_INTEGRATION_TEST( FPostFeature_PathTracing_OpenGL, PostFeatureLeavesTheAccumulationAndTheUncoveredPixelsUntouched )
{
    const FPostFeaturePathTracingRun Reference = RunPathTracingUnderPostFeature( false );
    const FPostFeaturePathTracingRun Covered   = RunPathTracingUnderPostFeature( true );

    LUMEN_CHECK_EQ( Covered.Readback.size(), Reference.Readback.size() );
    LUMEN_CHECK_TRUE( Covered.PostRecordCount > 0ULL );
    LUMEN_CHECK_EQ( Covered.SampleCount, Reference.SampleCount );

    /**
     * INFO: The post feature draws onto the resolved target only: the right half must match the reference run
     *       exactly (same accumulation, same resolve), and the left half must lose green under the half-covering red.
     */
    USize DifferingRightPixels = 0ULL;
    Float32 LeftGreenLoss      = 0.0F;
    for ( UInt32 Y = 0U; Y < TestExtentSize; ++Y )
    {
        for ( UInt32 X = 0U; X < TestExtentSize; ++X )
        {
            const USize Offset = ( static_cast<USize>( Y ) * TestExtentSize + X ) * 4ULL;
            if ( X >= TestExtentSize / 2U )
            {
                if ( Covered.Readback[Offset] != Reference.Readback[Offset] or
                     Covered.Readback[Offset + 1ULL] != Reference.Readback[Offset + 1ULL] or
                     Covered.Readback[Offset + 2ULL] != Reference.Readback[Offset + 2ULL] )
                {
                    ++DifferingRightPixels;
                }
            }
            else
            {
                LeftGreenLoss += static_cast<Float32>( static_cast<UInt32>( Reference.Readback[Offset + 1ULL] ) ) -
                                 static_cast<Float32>( static_cast<UInt32>( Covered.Readback[Offset + 1ULL] ) );
            }
        }
    }
    LUMEN_CHECK_EQ( DifferingRightPixels, 0ULL );
    LUMEN_CHECK_TRUE( LeftGreenLoss > 0.0F );
}

} // namespace Lumen
