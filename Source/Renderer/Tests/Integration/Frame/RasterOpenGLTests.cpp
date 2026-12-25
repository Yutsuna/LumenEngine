/**
 * @file RasterOpenGLTests.cpp
 * @brief Headless OpenGL image tests of the raster pass of the Surface materials.
 */

#include <Integration/Frame/OpenGLSceneSession.hpp>
#include <Integration/Frame/PostFeatureProbes.hpp>

#include <Algo/Any.hpp>
#include <Maths/Scalar.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Pair.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

using namespace Tests;

/* */

namespace
{

    /**
     * @struct FRasterScene
     * @brief A scene to draw, with what changes on the way before its image is read back.
     */
    struct FRasterScene final : FScene
    {
        FRenderSettings Settings{};
        /** Settings requested while the renderer runs, after its first frames. */
        TOptional<FRenderSettings> LiveSettings{};
        /** Where the last object moves to once the first frames are drawn. */
        TOptional<Maths::FVec3f> LivePosition{};
        /** Environment requested once the first frames are drawn. */
        TOptional<FRenderEnvironment> LiveEnvironment{};
        /** Frames drawn after each of these changes: from three on, the image read back was drawn with it. */
        UInt64 FramesAfterChange = 3ULL;
        /** Side the renderer starts at; it is then resized to the test extent. */
        UInt32 StartSide           = TestExtentSize;
        ERenderTechnique Technique = ERenderTechnique::Raster;
        /** Frames drawn before the image is read back: temporal methods need several. */
        UInt64 Frames = 3ULL;
        /** Draws a translucent quad over the left half of the image, as a user interface would. */
        Bool bOverlay = false;
    };

    [[nodiscard]] TOptional<FSurfaceDesc> MakeEmissiveSurface ( const Maths::FVec3f &InColor ) noexcept
    {
        return TOptional<FSurfaceDesc>{ FSurfaceDesc{
            .BaseColor = Maths::FVec3f{ 0.0F }, .Roughness = 1.0F, .Emission = InColor, .EmissionStrength = 1.0F } };
    }

    /* */

    [[nodiscard]] TVector<Byte> RenderRasterScene ( const FRasterScene &InScene, EAntiAliasingMethod *const OutActive = nullptr )
    {
        FRendererDesc Desc = MakeSessionDesc( InScene.Technique, InScene.Settings );
        Desc.Extent        = { InScene.StartSide, InScene.StartSide, 1U };
        Desc.Readback      = { static_cast<UInt64>( TestExtentSize ) * TestExtentSize * 4ULL };
        if ( InScene.bOverlay )
        {
            const TSharedPtr<FQuadPostFeature> Quad = MakeShared<FQuadPostFeature>( ERenderShaderFormat::Source );
            Desc.PostFeatures.push_back(
                { .Name = "Overlay", .Order = 0, .Feature = StaticCastSharedPtr<IRenderFeature>( Quad ) } );
        }

        FSceneSession Session( InScene, Desc );
        if ( InScene.StartSide != TestExtentSize )
        {
            Session.Resize( { TestExtentSize, TestExtentSize, 1U } );
        }
        Session.RenderFrames( InScene.Frames );

        if ( InScene.LiveSettings )
        {
            LUMEN_CHECK_HAS_VALUE( Session.GetRenderer().RequestSettings( *InScene.LiveSettings ) );
            Session.RenderFrames( InScene.FramesAfterChange );
        }
        if ( InScene.LivePosition )
        {
            Session.MoveObject( InScene.Objects.size() - 1ULL, *InScene.LivePosition );
            Session.RenderFrames( InScene.FramesAfterChange );
        }
        if ( InScene.LiveEnvironment )
        {
            LUMEN_CHECK_HAS_VALUE( Session.GetRenderer().RequestEnvironmentUpdate( *InScene.LiveEnvironment ) );
            Session.RenderFrames( InScene.FramesAfterChange );
        }
        if ( OutActive != nullptr )
        {
            *OutActive = Session.GetStatus().ActiveAntiAliasing;
        }
        return Session.Finish();
    }

    /**
     * @brief A floor seen from above, lit by a sun at 45 degrees, under a sphere whose shadow falls beside it: the pixels
     *        at InShadowColumn and InLitColumn of the middle row are on the floor on either side of the sphere.
     */
    constexpr UInt32 ShadowColumn = 46U;
    constexpr UInt32 LitColumn    = 18U;

    [[nodiscard]] FRasterScene MakeShadowScene ( const Maths::FVec3f &InCasterPosition ) noexcept
    {
        const TOptional<FSurfaceDesc> White = MakeMatteSurface( Maths::FVec3f{ 0.8F } );

        FRasterScene Scene;
        Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = White } );
        Scene.Objects.push_back( { .Mesh = MakeSphereMesh( 0.7F ), .Position = InCasterPosition, .Surface = White } );
        Scene.Camera->Position = Maths::FVec3f{ 0.0F, 6.0F, 0.0F };
        /**
         * INFO: The screen shows the world X axis from right to left: the shadow falls toward its negative side.
         */
        Scene.Environment = MakeSunEnvironment( { 1.0F, 1.0F, 0.0F }, Maths::FVec3f{ 2.0F } );
        return Scene;
    }

    /* */

    /** @brief Luminance of the floor in the shadow and beside it. */
    [[nodiscard]] TPair<Float32, Float32> ReadShadowAndLit ( const TVector<Byte> &InReadback ) noexcept
    {
        return { Luminance( ReadPixelRgb( InReadback, ShadowColumn, TestExtentSize / 2U ) ),
                 Luminance( ReadPixelRgb( InReadback, LitColumn, TestExtentSize / 2U ) ) };
    }

    /** @brief A white square seen from above, turned so that its edges cross the pixel rows obliquely. */
    [[nodiscard]] FRasterScene MakeEdgeScene ( const EAntiAliasingMethod InMethod, const UInt32 InSamples = 4U ) noexcept
    {
        FRasterScene Scene;
        Scene.Environment = MakeDarkEnvironment();
        Scene.Objects.push_back(
            { .Mesh = MakePlaneMesh( 0.8F ), .Surface = MakeEmissiveSurface( Maths::FVec3f{ 1.0F } ), .Yaw = 0.3F } );
        Scene.Settings.AntiAliasing.Method  = InMethod;
        Scene.Settings.AntiAliasing.Samples = InSamples;
        Scene.Frames                        = InMethod == EAntiAliasingMethod::TAA ? 24ULL : 3ULL;
        return Scene;
    }

    /* */

    /**
     * @struct FEdgeLevels
     * @brief What lies between the square and the background: how many pixels, and how many distinct shades.
     */
    struct FEdgeLevels final
    {
        UInt32 Pixels = 0U;
        UInt32 Shades = 0U;
    };

    [[nodiscard]] FEdgeLevels MeasureEdges ( const TVector<Byte> &InReadback ) noexcept
    {
        /** Dithering and rounding spread one shade over a few steps of the target. */
        constexpr Float32 ShadeWidth = 0.03F;
        const Float32 Full           = Luminance( ReadCenter( InReadback ) );

        FEdgeLevels Result;
        TVector<Float32> Shades;
        for ( UInt32 Row = 0U; Row < TestExtentSize; ++Row )
        {
            for ( UInt32 Column = 0U; Column < TestExtentSize; ++Column )
            {
                const Float32 Value = Luminance( ReadPixelRgb( InReadback, Column, Row ) );
                if ( Value < Full * 0.08F or Value > Full * 0.92F )
                {
                    continue;
                }
                ++Result.Pixels;
                const Bool bKnown = Algo::AnyOf( Shades, [Value] ( const Float32 InShade ) noexcept -> Bool
                {
                    return Maths::IsEqual( Value, InShade, ShadeWidth );
                } );
                if ( not bKnown )
                {
                    Shades.push_back( Value );
                }
            }
        }
        Result.Shades = static_cast<UInt32>( Shades.size() );
        return Result;
    }

    /** @brief A smooth glass of index 1.5 that tints what it lets through. */
    [[nodiscard]] TOptional<FSurfaceDesc> MakeGlassSurface ( const Maths::FVec3f &InTint, const Float32 InIor = 1.5F ) noexcept
    {
        return TOptional<FSurfaceDesc>{
            FSurfaceDesc{ .BaseColor = InTint, .Roughness = 0.0F, .Transmission = 1.0F, .IOR = InIor } };
    }

    /**
     * @brief An emissive surface that reflects nothing seen head on: a black conductor.
     */
    [[nodiscard]] TOptional<FSurfaceDesc> MakeBlackEmitter ( const Maths::FVec3f &InRadiance ) noexcept
    {
        TOptional<FSurfaceDesc> Surface = MakeEmissiveSurface( InRadiance );
        Surface->Metallic               = 1.0F;
        return Surface;
    }

    /* */

} // namespace

LUMEN_INTEGRATION_TEST( FAntiAliasing_OpenGL, EveryMethodGivesAnObliqueEdgeIntermediateLevels )
{
    LUMEN_CHECK_EQ( MeasureEdges( RenderRasterScene( MakeEdgeScene( EAntiAliasingMethod::None ) ) ).Pixels, 0U );
    for ( const EAntiAliasingMethod Method : { EAntiAliasingMethod::MSAA, EAntiAliasingMethod::FXAA, EAntiAliasingMethod::TAA } )
    {
        EAntiAliasingMethod Active = EAntiAliasingMethod::None;
        const TVector<Byte> Image  = RenderRasterScene( MakeEdgeScene( Method ), &Active );
        LUMEN_CHECK_EQ( Active, Method );
        LUMEN_CHECK_TRUE( MeasureEdges( Image ).Pixels > 10U );
        /**
         * INFO: Only the edges change: the square and the background keep their colours.
         */
        LUMEN_CHECK_TRUE( Luminance( ReadCenter( Image ) ) > 0.7F );
        LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( Image, 2U, 2U ) ) < 0.02F );
    }
}

LUMEN_INTEGRATION_TEST( FAntiAliasing_OpenGL, EightSamplesGradeAnEdgeFinerThanTwo )
{
    const FEdgeLevels Two   = MeasureEdges( RenderRasterScene( MakeEdgeScene( EAntiAliasingMethod::MSAA, 2U ) ) );
    const FEdgeLevels Eight = MeasureEdges( RenderRasterScene( MakeEdgeScene( EAntiAliasingMethod::MSAA, 8U ) ) );
    LUMEN_CHECK_TRUE( Two.Pixels > 0U );
    LUMEN_CHECK_TRUE( Eight.Shades > Two.Shades + 1U );
}

LUMEN_INTEGRATION_TEST( FAntiAliasing_OpenGL, AMovingObjectLeavesNoTrailUnderTaa )
{
    FRasterScene Scene        = MakeEdgeScene( EAntiAliasingMethod::TAA );
    Scene.Objects[0].Mesh     = MakePlaneMesh( 0.4F );
    Scene.Objects[0].Position = { 0.8F, 0.0F, 0.0F };
    Scene.LivePosition        = TOptional<Maths::FVec3f>{ Maths::FVec3f{ -0.8F, 0.0F, 0.0F } };

    /**
     * INFO: The screen shows the world X axis from right to left: the square starts left of the center and moves right.
     */
    constexpr UInt32 LeftColumn  = 18U;
    constexpr UInt32 RightColumn = 46U;
    const TVector<Byte> Image    = RenderRasterScene( Scene );
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( Image, LeftColumn, TestExtentSize / 2U ) ) < 0.02F );
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( Image, RightColumn, TestExtentSize / 2U ) ) > 0.7F );
}

LUMEN_INTEGRATION_TEST( FAntiAliasing_OpenGL, FxaaLeavesWhatIsDrawnOverTheImageAsItIs )
{
    FRasterScene Scene = MakeEdgeScene( EAntiAliasingMethod::None );
    Scene.bOverlay     = true;

    const TVector<Byte> Plain          = RenderRasterScene( Scene );
    Scene.Settings.AntiAliasing.Method = EAntiAliasingMethod::FXAA;
    const TVector<Byte> Filtered       = RenderRasterScene( Scene );

    /**
     * INFO: Above the square the background is uniform: only the overlay, and its straight edge, is there.
     */
    for ( UInt32 Column = 0U; Column < TestExtentSize; ++Column )
    {
        const Maths::FVec3f Expected = ReadPixelRgb( Plain, Column, 2U );
        CheckNear( ReadPixelRgb( Filtered, Column, 2U ), Expected, 0.009F );
    }
}

LUMEN_INTEGRATION_TEST( FAntiAliasing_OpenGL, TheMethodChangesWhileRunning )
{
    for ( const EAntiAliasingMethod Method : { EAntiAliasingMethod::MSAA, EAntiAliasingMethod::FXAA, EAntiAliasingMethod::TAA } )
    {
        FRasterScene Scene = MakeEdgeScene( EAntiAliasingMethod::None );
        Scene.LiveSettings.Emplace( Scene.Settings );
        Scene.LiveSettings->AntiAliasing.Method = Method;

        EAntiAliasingMethod Active = EAntiAliasingMethod::None;
        LUMEN_CHECK_TRUE( MeasureEdges( RenderRasterScene( Scene, &Active ) ).Pixels > 0U );
        LUMEN_CHECK_EQ( Active, Method );

        /**
         * INFO: And back: nothing of the previous method stays.
         */
        FRasterScene Back = MakeEdgeScene( Method );
        Back.LiveSettings.Emplace( Back.Settings );
        Back.LiveSettings->AntiAliasing.Method = EAntiAliasingMethod::None;
        LUMEN_CHECK_EQ( MeasureEdges( RenderRasterScene( Back ) ).Pixels, 0U );
    }
}

LUMEN_INTEGRATION_TEST( FAntiAliasing_OpenGL, PathTracingAppliesFxaaOnly )
{
    for ( const EAntiAliasingMethod Method : { EAntiAliasingMethod::MSAA, EAntiAliasingMethod::FXAA, EAntiAliasingMethod::TAA } )
    {
        FRasterScene Scene = MakeEdgeScene( Method );
        Scene.Technique    = ERenderTechnique::PathTracing;

        EAntiAliasingMethod Active = EAntiAliasingMethod::None;
        LUMEN_CHECK_TRUE( Luminance( ReadCenter( RenderRasterScene( Scene, &Active ) ) ) > 0.7F );
        LUMEN_CHECK_EQ( Active, Method == EAntiAliasingMethod::FXAA ? Method : EAntiAliasingMethod::None );
    }
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, SphereCastsDarkerShadowOnSunlitFloor )
{
    for ( const UInt32 Cascades : { 1U, FShadowSettings::MaxCascades } )
    {
        FRasterScene Scene              = MakeShadowScene( { 0.0F, 1.1F, 0.0F } );
        Scene.Settings.Shadows.Cascades = Cascades;

        const auto [Shadowed, Lit] = ReadShadowAndLit( RenderRasterScene( Scene ) );
        LUMEN_CHECK_TRUE( Lit > 0.5F );
        LUMEN_CHECK_TRUE( Shadowed < Lit * 0.25F );
    }
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, ShadowsAreSwitchedAndResizedWhileRunning )
{
    FRasterScene Scene              = MakeShadowScene( { 0.0F, 1.1F, 0.0F } );
    Scene.Settings.Shadows.bEnabled = false;

    const auto [Unshadowed, Reference] = ReadShadowAndLit( RenderRasterScene( Scene ) );
    LUMEN_CHECK( Maths::IsEqual( Unshadowed, Reference, 0.02F ) );

    Scene.LiveSettings.Emplace( Scene.Settings );
    Scene.LiveSettings->Shadows = { .Resolution = 512U, .Cascades = 2U };
    const auto [Shadowed, Lit]  = ReadShadowAndLit( RenderRasterScene( Scene ) );
    LUMEN_CHECK_TRUE( Shadowed < Lit * 0.25F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, ShadowsStopAtTheShadowDistance )
{
    FRasterScene Scene              = MakeShadowScene( { 0.0F, 1.1F, 0.0F } );
    Scene.Settings.Shadows.Distance = 3.0F;

    const auto [Shadowed, Lit] = ReadShadowAndLit( RenderRasterScene( Scene ) );
    LUMEN_CHECK( Maths::IsEqual( Shadowed, Lit, 0.02F ) );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, ACasterFarTowardTheSunStillShadows )
{
    /**
     * INFO: Well past every cascade on the sun side: only depth clamping keeps it in the map.
     */
    FRasterScene Scene              = MakeShadowScene( { 40.0F, 41.1F, 0.0F } );
    Scene.Settings.Shadows.Distance = 8.0F;

    const auto [Shadowed, Lit] = ReadShadowAndLit( RenderRasterScene( Scene ) );
    LUMEN_CHECK_TRUE( Shadowed < Lit * 0.25F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, TheCloudShadowFollowsTheLightGraduallyThenIsExact )
{
    /**
     * INFO: The wind brings a cloud between the sun and the floor in one image: the floor would go dark at once, as it does
     *       when the sun moves fast.
     */
    constexpr Float32 OneLevel   = 1.0F / 255.0F;
    constexpr Float32 ClearWind  = 750.0F;
    constexpr Float32 CloudyWind = 250.0F;

    FRasterScene Scene;
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = MakeMatteSurface( Maths::FVec3f{ 0.8F } ) } );
    Scene.Environment                 = MakeSunEnvironment( { 1.0F, 0.6F, 0.3F }, Maths::FVec3f{ 1.0F } );
    Scene.Environment.CloudCoverage   = 0.4F;
    Scene.Environment.CloudWindOffset = ClearWind;
    Scene.UniformSky.Reset();
    const auto ReadFloor = [] ( const FRasterScene &InScene ) -> Float32
    {
        return Luminance( ReadCenter( RenderRasterScene( InScene ) ) );
    };
    const Float32 Sunlit = ReadFloor( Scene );

    FRenderEnvironment Cloudy = Scene.Environment;
    Cloudy.CloudWindOffset    = CloudyWind;
    Cloudy.Generation         = Scene.Environment.Generation + 1ULL;
    FRasterScene Shaded       = Scene;
    Shaded.Environment        = Cloudy;
    const Float32 Exact       = ReadFloor( Shaded );
    LUMEN_CHECK_TRUE( Sunlit - Exact > 0.1F );

    Scene.LiveEnvironment.Emplace( Cloudy );
    LUMEN_CHECK_TRUE( ReadFloor( Scene ) > 0.5F * ( Sunlit + Exact ) );

    Scene.Settings.Shadows.CloudHistory = 1U;
    LUMEN_CHECK_TRUE( Maths::Abs( ReadFloor( Scene ) - Exact ) <= OneLevel );

    Scene.Settings.Shadows.CloudHistory = 8U;
    Scene.FramesAfterChange             = 64ULL;
    LUMEN_CHECK_TRUE( Maths::Abs( ReadFloor( Scene ) - Exact ) <= OneLevel );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, AnalyticLambertMatchesSunIrradiance )
{
    constexpr Maths::FVec3f Albedo{ 0.6F, 0.4F, 0.2F };
    constexpr Maths::FVec3f SunIrradiance{ 2.0F };

    FRasterScene Scene;
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = MakeMatteSurface( Albedo ) } );
    Scene.Environment = MakeSunEnvironment( { 0.0F, 1.0F, 0.0F }, SunIrradiance );

    /**
     * INFO: The same expectation as the path tracer: both light a Lambert surface by the same irradiance.
     */
    CheckNear( ReadCenter( RenderRasterScene( Scene ) ),
               ExpectedDisplayColor( ( Albedo * SunIrradiance ) * ( 1.0F / Maths::Pi<Float32> )), 0.04F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, UniformSkyLightsASurfaceByItsAlbedo )
{
    constexpr Maths::FVec3f Albedo{ 0.6F, 0.4F, 0.2F };
    constexpr Float32 SkyRadianceValue = 0.5F;
    /** Reflectance of a dielectric of index 1.5 seen head on. */
    constexpr Float32 Specular = 0.04F;

    FRasterScene Scene;
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = MakeMatteSurface( Albedo ) } );
    Scene.Environment = MakeDarkEnvironment();
    Scene.UniformSky  = TOptional<Maths::FVec3f>{ Maths::FVec3f{ SkyRadianceValue } };

    const Maths::FVec3f Expected = ( Albedo * ( 1.0F - Specular ) + Maths::FVec3f{ Specular } ) * SkyRadianceValue;
    CheckNear( ReadCenter( RenderRasterScene( Scene ) ), ExpectedDisplayColor( Expected ), 0.03F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, MirrorSphereReflectsSunDisc )
{
    const TVector<Byte> Image = RenderRasterScene( { MakeMirrorSphereScene() } );
    LUMEN_CHECK_TRUE( Luminance( ReadCenter( Image ) ) > 0.7F );
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( Image, 2U, 2U ) ) < 0.02F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, NearestSurfaceHidesTheOtherWhateverTheDrawOrder )
{
    const FSceneObject Near{
        .Mesh = MakePlaneMesh( 0.5F ), .Position = { 0.0F, 1.0F, 0.0F }, .Surface = MakeEmissiveSurface( { 0.0F, 1.0F, 0.0F } ) };
    const FSceneObject Far{ .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeEmissiveSurface( { 1.0F, 0.0F, 0.0F } ) };

    for ( const Bool bNearFirst : { true, false } )
    {
        FRasterScene Scene;
        Scene.Environment = MakeDarkEnvironment();
        Scene.Objects.push_back( bNearFirst ? Near : Far );
        Scene.Objects.push_back( bNearFirst ? Far : Near );

        const TVector<Byte> Readback = RenderRasterScene( Scene );
        const Maths::FVec3f Center   = ReadCenter( Readback );
        const Maths::FVec3f Corner   = ReadPixelRgb( Readback, 2U, 2U );
        LUMEN_CHECK_TRUE( Center.Y > 0.5F and Center.X < 0.05F );
        LUMEN_CHECK_TRUE( Corner.X > 0.5F and Corner.Y < 0.05F );
    }
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, ShaderMaterialIsDrawnUnlitAndDepthTestedAgainstSurfaces )
{
    /**
     * INFO: Half resolution: the depth the shader material is tested against is the upscaled one.
     */
    for ( const Float32 RenderScale : { 1.0F, 0.5F } )
    {
        for ( const Bool bAbove : { true, false } )
        {
            FRasterScene Scene;
            Scene.Environment                = MakeDarkEnvironment();
            Scene.Settings.Image.RenderScale = RenderScale;
            Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeEmissiveSurface( { 1.0F, 0.0F, 0.0F } ) } );
            Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 0.5F ), .Position = { 0.0F, bAbove ? 0.5F : -0.5F, 0.0F } } );

            const Maths::FVec3f Center = ReadCenter( RenderRasterScene( Scene ) );
            if ( bAbove )
            {
                CheckNear( Center, Maths::FVec3f{ 1.0F }, 0.01F );
            }
            else
            {
                LUMEN_CHECK_TRUE( Center.X > 0.5F and Center.Y < 0.05F );
            }
        }
    }
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, GlassTintsTheSkyBehindItAndReflectsIt )
{
    constexpr Maths::FVec3f Tint{ 1.0F, 0.5F, 0.25F };
    constexpr Float32 SkyValue = 0.5F;
    /** Reflectance of a dielectric of index 1.5 seen head on. */
    constexpr Float32 Reflectance = 0.04F;

    FRasterScene Scene;
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeGlassSurface( Tint ) } );
    Scene.Environment = MakeDarkEnvironment();
    Scene.UniformSky  = TOptional<Maths::FVec3f>{ Maths::FVec3f{ SkyValue } };

    const Maths::FVec3f Expected = ( Tint * ( 1.0F - Reflectance ) + Maths::FVec3f{ Reflectance } ) * SkyValue;
    CheckNear( ReadCenter( RenderRasterScene( Scene ) ), ExpectedDisplayColor( Expected ), 0.02F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, StackedGlassBlendsFromTheFarthestToTheNearestInBothOrders )
{
    constexpr Maths::FVec3f LowerTint{ 1.0F, 0.2F, 0.2F };
    constexpr Maths::FVec3f UpperTint{ 0.2F, 0.2F, 1.0F };
    constexpr Float32 Reflectance = 0.04F;

    const FSceneObject Floor{ .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeBlackEmitter( Maths::FVec3f{ 1.0F } ) };
    const FSceneObject Lower{
        .Mesh = MakePlaneMesh( 10.0F ), .Position = { 0.0F, 0.5F, 0.0F }, .Surface = MakeGlassSurface( LowerTint ) };
    const FSceneObject Upper{
        .Mesh = MakePlaneMesh( 10.0F ), .Position = { 0.0F, 1.0F, 0.0F }, .Surface = MakeGlassSurface( UpperTint ) };

    /**
     * INFO: Each glass lets its tint through and adds its reflection of the sky, of radiance one.
     */
    const Maths::FVec3f Reflected{ Reflectance };
    const Maths::FVec3f AboveLower = Reflected + ( LowerTint * ( 1.0F - Reflectance ) ) * Maths::FVec3f{ 1.0F };
    const Maths::FVec3f AboveUpper = Reflected + ( UpperTint * ( 1.0F - Reflectance ) ) * AboveLower;

    for ( const Bool bLowerFirst : { true, false } )
    {
        FRasterScene Scene;
        Scene.Environment = MakeDarkEnvironment();
        Scene.UniformSky  = TOptional<Maths::FVec3f>{ Maths::FVec3f{ 1.0F } };
        Scene.Objects.push_back( Floor );
        Scene.Objects.push_back( bLowerFirst ? Lower : Upper );
        Scene.Objects.push_back( bLowerFirst ? Upper : Lower );

        CheckNear( ReadCenter( RenderRasterScene( Scene ) ), ExpectedDisplayColor( AboveUpper ), 0.02F );
    }
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, GlassBehindAnOpaqueSurfaceIsHidden )
{
    FRasterScene Scene;
    Scene.Environment = MakeDarkEnvironment();
    Scene.Objects.push_back( { .Mesh     = MakePlaneMesh( 10.0F ),
                               .Position = { 0.0F, 0.5F, 0.0F },
                               .Surface  = MakeBlackEmitter( { 1.0F, 0.0F, 0.0F } ) } );
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeGlassSurface( { 0.0F, 1.0F, 0.0F } ) } );
    Scene.UniformSky = TOptional<Maths::FVec3f>{ Maths::FVec3f{ 1.0F } };

    CheckNear( ReadCenter( RenderRasterScene( Scene ) ), ExpectedDisplayColor( { 1.0F, 0.0F, 0.0F } ), 0.02F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, GlassBendsTheSkySeenThroughIt )
{
    /**
     * INFO: A sun under the horizon, where a ray entering a glass of index 2 at 45 degrees goes: straight rays see the
     *       dark ground beside it.
     */
    FRasterScene Scene;
    Scene.Camera->Position = Maths::FVec3f{ 0.0F, 1.0F, 1.0F };
    Scene.Camera->Target   = Maths::FVec3f{ 0.0F };
    Scene.UniformSky.Reset();
    Scene.Environment                     = MakeSunEnvironment( { 0.0F, -0.935F, -0.354F }, Maths::FVec3f{ 0.5F } );
    Scene.Environment.SunCosAngularRadius = 0.99F;

    const Float32 Bare = Luminance( ReadCenter( RenderRasterScene( Scene ) ) );

    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeGlassSurface( Maths::FVec3f{ 1.0F }, 1.0F ) } );
    LUMEN_CHECK( Maths::IsEqual( Luminance( ReadCenter( RenderRasterScene( Scene ) ) ), Bare, 0.01F ) );

    Scene.Objects[0].Surface = MakeGlassSurface( Maths::FVec3f{ 1.0F }, 2.0F );
    LUMEN_CHECK_TRUE( Luminance( ReadCenter( RenderRasterScene( Scene ) ) ) > Bare + 0.3F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, AnEmissiveSphereLightsTheFloorLessTheFartherItIs )
{
    constexpr Float32 Albedo     = 0.8F;
    constexpr Float32 Specular   = 0.04F;
    constexpr Float32 Radiance   = 20.0F;
    constexpr Float32 Radius     = 0.2F;
    constexpr Float32 Height     = 1.0F;
    constexpr Float32 SideOffset = 1.5F;
    /** Columns of the floor, from under the sphere outward: the screen shows the world X axis from right to left. */
    constexpr UInt32 Columns[]      = { 18U, 32U, 45U, 59U };
    constexpr UInt32 AnalyticColumn = 32U;

    FRasterScene Scene;
    Scene.Camera->Position = Maths::FVec3f{ 0.0F, 4.0F, 0.0F };
    Scene.Environment      = MakeDarkEnvironment();
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = MakeMatteSurface( Maths::FVec3f{ Albedo } ) } );
    Scene.Objects.push_back( { .Mesh     = MakeSphereMesh( Radius ),
                               .Position = { SideOffset, Height, 0.0F },
                               .Surface  = MakeBlackEmitter( Maths::FVec3f{ Radiance } ) } );

    const TVector<Byte> Readback = RenderRasterScene( Scene );

    Float32 Previous = 1.0F;
    for ( const UInt32 Column : Columns )
    {
        const Float32 Value = Luminance( ReadPixelRgb( Readback, Column, TestExtentSize / 2U ) );
        LUMEN_CHECK_TRUE( Value > 0.02F and Value < Previous );
        Previous = Value;
    }

    /**
     * INFO: A small sphere light sends a Lambert surface albedo * L * R^2 * h / d^3.
     */
    const Float32 Distance = Maths::Sqrt( SideOffset * SideOffset + Height * Height );
    const Float32 Expected =
        Albedo * ( 1.0F - Specular ) * Radiance * Radius * Radius * Height / ( Distance * Distance * Distance );
    CheckNear( ReadPixelRgb( Readback, AnalyticColumn, TestExtentSize / 2U ), ExpectedDisplayColor( Maths::FVec3f{ Expected } ),
               0.04F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, SkyFillsThePixelsNoSurfaceCovers )
{
    FRasterScene Scene;
    Scene.Camera->Position = Maths::FVec3f{ 0.0F, 1.0F, 0.0F };
    Scene.Camera->Target   = Maths::FVec3f{ 0.0F, 1.2F, -1.0F };
    Scene.UniformSky.Reset();
    Scene.Environment.Generation = 1ULL;

    const TVector<Byte> Readback = RenderRasterScene( Scene );
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( Readback, 32U, 2U ) ) > 0.02F );
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( Readback, 32U, 61U ) ) > 0.02F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, ResizeRecreatesTheTargets )
{
    FRasterScene Scene;
    Scene.Environment = MakeDarkEnvironment();
    Scene.StartSide   = TestExtentSize / 2U;
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeEmissiveSurface( { 1.0F, 0.0F, 0.0F } ) } );

    const TVector<Byte> Readback = RenderRasterScene( Scene );
    const Maths::FVec3f Corner   = ReadPixelRgb( Readback, TestExtentSize - 2U, TestExtentSize - 2U );
    LUMEN_CHECK_TRUE( Corner.X > 0.5F and Corner.Y < 0.05F );
}

LUMEN_INTEGRATION_TEST( FAntiAliasing_OpenGL, ShaderMaterialsAreOccludedAtTheSamePixelsWithEveryDepthTheySee )
{
    /**
     * INFO: A shader material under an oblique square: the edge of the square over it is decided by the depth alone.
     */
    FRasterScene Scene;
    Scene.Environment = MakeDarkEnvironment();
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 2.0F ), .Position = { 0.0F, -0.5F, 0.0F } } );
    Scene.Objects.push_back( { .Mesh     = MakePlaneMesh( 0.5F ),
                               .Position = { 0.0F, 0.5F, 0.0F },
                               .Surface  = MakeEmissiveSurface( { 1.0F, 0.0F, 0.0F } ),
                               .Yaw      = 0.3F } );

    const auto CountForwardPixels = [&Scene] ( const EAntiAliasingMethod InMethod, const UInt64 InFrames )
    {
        Scene.Settings.AntiAliasing.Method = InMethod;
        Scene.Frames                       = InFrames;
        const TVector<Byte> Readback       = RenderRasterScene( Scene );
        UInt32 Count                       = 0U;
        for ( UInt32 Row = 0U; Row < TestExtentSize; ++Row )
        {
            for ( UInt32 Column = 0U; Column < TestExtentSize; ++Column )
            {
                const Maths::FVec3f Color = ReadPixelRgb( Readback, Column, Row );
                Count += Color.Y > 0.99F and Color.Z > 0.99F ? 1U : 0U;
            }
        }
        return Count;
    };

    const UInt32 Expected = CountForwardPixels( EAntiAliasingMethod::None, 3ULL );
    LUMEN_CHECK_TRUE( Expected > 0U );
    LUMEN_CHECK_EQ( CountForwardPixels( EAntiAliasingMethod::MSAA, 3ULL ), Expected );
    /**
     * INFO: Frames whose jitters differ.
     */
    for ( const UInt64 Frames : { 8ULL, 9ULL, 11ULL } )
    {
        LUMEN_CHECK_EQ( CountForwardPixels( EAntiAliasingMethod::TAA, Frames ), Expected );
    }
}

LUMEN_INTEGRATION_TEST( FAntiAliasing_OpenGL, TheSkyWithoutACameraIsDrawnUnderEveryMethod )
{
    FRasterScene Scene;
    Scene.Camera.Reset();
    Scene.UniformSky.Emplace( Maths::FVec3f{ 0.5F } );

    Scene.Settings.AntiAliasing.Method = EAntiAliasingMethod::None;
    const Maths::FVec3f Sky            = ReadCenter( RenderRasterScene( Scene ) );
    LUMEN_CHECK_TRUE( Luminance( Sky ) > 0.1F );

    Scene.Settings.AntiAliasing.Method = EAntiAliasingMethod::TAA;
    Scene.Frames                       = 8ULL;
    CheckNear( ReadCenter( RenderRasterScene( Scene ) ), Sky, 0.02F );
}

} // namespace Lumen
