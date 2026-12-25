/**
 * @file RasterOpenGLTests.cpp
 * @brief Headless OpenGL image tests of the raster pass of the Surface materials.
 */

#include <Renderer/Execution/RendererSession.hpp>

#include <Algo/Any.hpp>
#include <Integration/Frame/ForwardTestShaders.hpp>
#include <Integration/Frame/OpenGLSceneProbes.hpp>
#include <Integration/Frame/PostFeatureProbes.hpp>

#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Pair.hpp>

namespace Lumen
{

using namespace Tests;

/* */

namespace
{

    /**
     * @struct FRasterObject
     * @brief One drawn mesh, placed along the vertical axis; without a surface it takes the triangle test shaders.
     */
    struct FRasterObject final
    {
        FSimpleMeshData Mesh;
        Maths::FVec3f Position{};
        TOptional<FSurfaceDesc> Surface{};
        Float32 Yaw = 0.0F; /**< Turn around the vertical axis, in radians. */
    };

    /**
     * @struct FRasterScene
     * @brief A frame to draw: its objects, its camera and its light. No override keeps the sky of the environment.
     */
    struct FRasterScene final
    {
        TVector<FRasterObject> Objects;
        Maths::FVec3f CameraPosition{ 0.0F, 3.0F, 0.0F };
        Maths::FVec3f CameraTarget{ 0.0F, 0.0F, 0.01F };
        FRenderEnvironment Environment{};
        TOptional<Maths::FVec3f> UniformSky{ Maths::FVec3f{ 0.0F } };
        Float32 RenderScale = 1.0F;
        FShadowSettings Shadows{};
        /** Shadow settings requested while the renderer runs, after its first frames. */
        TOptional<FShadowSettings> LiveShadows{};
        /** Side the renderer starts at; it is then resized to the test extent. */
        UInt32 StartSide = TestExtentSize;
        FAntiAliasingSettings AntiAliasing{};
        /** Anti-aliasing requested while the renderer runs, after its first frames. */
        TOptional<FAntiAliasingSettings> LiveAntiAliasing{};
        /** Where the last object moves to once the first frames are drawn. */
        TOptional<Maths::FVec3f> LivePosition{};
        ERenderTechnique Technique = ERenderTechnique::Raster;
        /** Frames drawn before the image is read back: temporal methods need several. */
        UInt64 Frames = 3ULL;
        /** Draws a translucent quad over the left half of the image, as a user interface would. */
        Bool bOverlay = false;
        /** Without a camera in the scene, the renderer draws with its default one. */
        Bool bCamera = true;
    };

    /** @brief Environment with neither sun nor cloud: what is lit, is lit by the sky or by itself. */
    [[nodiscard]] FRenderEnvironment MakeDarkEnvironment () noexcept
    {
        FRenderEnvironment Environment;
        Environment.SunColor      = Maths::FVec3f{ 0.0F };
        Environment.CloudCoverage = 0.0F;
        Environment.Generation    = 1ULL;
        return Environment;
    }

    /* */

    [[nodiscard]] TOptional<FSurfaceDesc> MakeEmissiveSurface ( const Maths::FVec3f &InColor ) noexcept
    {
        return TOptional<FSurfaceDesc>{ FSurfaceDesc{
            .BaseColor = Maths::FVec3f{ 0.0F }, .Roughness = 1.0F, .Emission = InColor, .EmissionStrength = 1.0F } };
    }

    /* */

    /** @brief Requests frames until one of InMinimumFrame or later, at the test extent, has been read back. */
    void PumpRasterFrame ( FRenderer &InRenderer, const UInt64 InMinimumFrame )
    {
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + SampleWaitTimeoutSeconds;
        InRenderer.SwapStatusBuffers();
        UInt64 NextFrameIndex = InRenderer.GetStatus().LastConsumedFrame + 1ULL;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            static_cast<void>( InRenderer.RequestRender( NextFrameIndex ) );
            InRenderer.SwapStatusBuffers();
            const FRenderFrameStatus &Status = InRenderer.GetStatus();
            if ( Status.Result == ERenderFrameResult::RHIError or Status.Result == ERenderFrameResult::GraphError )
            {
                break;
            }
            if ( Status.LastConsumedFrame >= InMinimumFrame and
                 Status.ReadbackByteCount == static_cast<UInt64>( TestExtentSize ) * TestExtentSize * 4ULL )
            {
                return;
            }
            if ( Status.LastConsumedFrame >= NextFrameIndex )
            {
                ++NextFrameIndex;
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        LUMEN_CHECK_MSG( false, "OpenGL raster frames did not complete in time." );
    }

    /* */

    [[nodiscard]] TVector<Byte> RenderRasterScene ( const FRasterScene &InScene, EAntiAliasingMethod *const OutActive = nullptr )
    {
        const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();

        constexpr FRenderProxyId CameraProxy{ 1ULL };
        const FRenderCameraRecord Camera{
            .ProxyId = CameraProxy,
            .View    = Maths::FMat4x4f::LookAt( InScene.CameraPosition, InScene.CameraTarget, Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
            .Projection = Maths::FMat4x4f::Perspective( 60.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
            .Flags      = ERenderCameraFlags::Active,
        };

        TVector<FRenderTransformRecord> Transforms;
        TVector<FRenderMeshRecord> Meshes;
        Transforms.push_back( { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible } );

        FRenderer Renderer;
        for ( USize Index = 0ULL; Index < InScene.Objects.size(); ++Index )
        {
            const FRasterObject &Object = InScene.Objects[Index];
            const FRenderGeometryId Geometry{ static_cast<UInt64>( Index ) + 1ULL };
            const FRenderMaterialId Material{ static_cast<UInt64>( Index ) + 100ULL };
            const FRenderProxyId Proxy{ static_cast<UInt64>( Index ) + 2ULL };

            Transforms.push_back(
                { .ProxyId        = Proxy,
                  .WorldTransform = Maths::FMat4x4f::Translate( Object.Position ) * Maths::FMat4x4f::RotateY( Object.Yaw ),
                  .Flags          = ERenderTransformFlags::Visible } );
            Meshes.push_back( { .ProxyId        = Proxy,
                                .GeometryId     = Geometry,
                                .MaterialId     = Material,
                                .TransformIndex = static_cast<UInt64>( Index ) + 1ULL,
                                .Flags          = ERenderMeshFlags::Visible } );

            LUMEN_CHECK_HAS_VALUE(
                Renderer.RegisterGeometry( { .Id        = Geometry,
                                             .Positions = { Object.Mesh.Positions.data(), Object.Mesh.Positions.size() },
                                             .Normals   = { Object.Mesh.Normals.data(), Object.Mesh.Normals.size() },
                                             .Indices   = { Object.Mesh.Indices.data(), Object.Mesh.Indices.size() } } ) );
            FRenderMaterialAssetDesc MaterialDesc{ .Id = Material, .Shaders = {}, .Surface = Object.Surface };
            if ( not Object.Surface )
            {
                MaterialDesc.Shaders = MakeShared<const FRenderShaderSet>( MakeTriangleShaders() );
            }
            LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial( MaterialDesc ) );
        }

        FRenderSnapshotStream Stream(
            { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
        FSceneExtractor Extractor( Stream );
        const auto PublishScene = [&] ( const UInt64 InFrameIndex )
        {
            LUMEN_CHECK_HAS_VALUE(
                Extractor.Publish( { .WorldId    = 1ULL,
                                     .FrameIndex = InFrameIndex,
                                     .Transforms = TSpan<const FRenderTransformRecord>{ Transforms.data(), Transforms.size() },
                                     .Meshes     = TSpan<const FRenderMeshRecord>{ Meshes.data(), Meshes.size() },
                                     .Cameras = TSpan<const FRenderCameraRecord>{ &Camera, InScene.bCamera ? 1ULL : 0ULL } } ) );
        };
        PublishScene( 1ULL );

        LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( InScene.Environment ) );
        FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, InScene.UniformSky );

        FRendererDesc Desc;
        Desc.SnapshotStream        = &Stream;
        Desc.Extent                = { InScene.StartSide, InScene.StartSide, 1U };
        Desc.Backend               = ERendererBackend::OpenGL;
        Desc.CommandCapacity       = 64ULL;
        Desc.ProxyCapacity         = 8ULL;
        Desc.AssetCapacity         = 8ULL;
        Desc.Readback              = { TestExtentSize * TestExtentSize * 4ULL };
        Desc.RasterShaders         = GetRasterShaders();
        Desc.Settings.Image        = { .RenderScale = InScene.RenderScale };
        Desc.Settings.Shadows      = InScene.Shadows;
        Desc.Settings.AntiAliasing = InScene.AntiAliasing;
        Desc.Technique             = InScene.Technique;
        if ( InScene.Technique == ERenderTechnique::PathTracing )
        {
            Desc.PathTracingShaders = GetPathTracingShaders();
        }
        if ( InScene.bOverlay )
        {
            const TSharedPtr<FQuadPostFeature> Quad = MakeShared<FQuadPostFeature>( ERenderShaderFormat::Source );
            Desc.PostFeatures.push_back(
                { .Name = "Overlay", .Order = 0, .Feature = StaticCastSharedPtr<IRenderFeature>( Quad ) } );
        }
        StartOrReport( Renderer, Device, Desc );

        if ( InScene.StartSide != TestExtentSize )
        {
            LUMEN_CHECK_HAS_VALUE( Renderer.RequestResize( { TestExtentSize, TestExtentSize, 1U } ) );
        }
        PumpRasterFrame( Renderer, InScene.Frames );

        /**
         * INFO: The readback of a frame asked after a change, so that it is one drawn with it.
         */
        const auto PumpChange = [&Renderer] ()
        {
            Renderer.SwapStatusBuffers();
            PumpRasterFrame( Renderer, Renderer.GetStatus().LastConsumedFrame + 3ULL );
        };
        if ( InScene.LiveShadows or InScene.LiveAntiAliasing )
        {
            FRenderSettings Settings = Desc.Settings;
            Settings.Shadows         = InScene.LiveShadows.ValueOr( Settings.Shadows );
            Settings.AntiAliasing    = InScene.LiveAntiAliasing.ValueOr( Settings.AntiAliasing );
            LUMEN_CHECK_HAS_VALUE( Renderer.RequestSettings( Settings ) );
            PumpChange();
        }
        if ( InScene.LivePosition )
        {
            Transforms.back().WorldTransform = Maths::FMat4x4f::Translate( *InScene.LivePosition );
            PublishScene( 2ULL );
            PumpChange();
        }
        LUMEN_CHECK_TRUE( Renderer.DrainAssetFailures().empty() );
        if ( OutActive != nullptr )
        {
            Renderer.SwapStatusBuffers();
            *OutActive = Renderer.GetStatus().ActiveAntiAliasing;
        }
        Renderer.RequestStop();
        Renderer.Join();

        const auto Readback = Renderer.GetReadbackData();
        LUMEN_CHECK_HAS_VALUE( Readback );
        return Readback ? TVector<Byte>( Readback->begin(), Readback->end() ) : TVector<Byte>{};
    }

    /* */

    [[nodiscard]] Maths::FVec3f ReadCenter ( const TVector<Byte> &InReadback ) noexcept
    {
        return ReadPixelRgb( { InReadback.data(), InReadback.size() }, TestExtentSize / 2U, TestExtentSize / 2U );
    }

    /* */

    void CheckNear ( const Maths::FVec3f &InColor, const Maths::FVec3f &InExpected, const Float32 InTolerance )
    {
        LUMEN_CHECK( Maths::IsEqual( InColor.X, InExpected.X, InTolerance ) );
        LUMEN_CHECK( Maths::IsEqual( InColor.Y, InExpected.Y, InTolerance ) );
        LUMEN_CHECK( Maths::IsEqual( InColor.Z, InExpected.Z, InTolerance ) );
    }

    /**
     * @brief A floor seen from above, lit by a sun at 45 degrees, under a sphere whose shadow falls beside it: the pixels
     *        at InShadowColumn and InLitColumn of the middle row are on the floor on either side of the sphere.
     */
    constexpr UInt32 ShadowColumn = 46U;
    constexpr UInt32 LitColumn    = 18U;

    [[nodiscard]] FRasterScene MakeShadowScene ( const Maths::FVec3f &InCasterPosition ) noexcept
    {
        const TOptional<FSurfaceDesc> White{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.8F }, .Roughness = 1.0F } };

        FRasterScene Scene;
        Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = White } );
        Scene.Objects.push_back( { .Mesh = MakeSphereMesh( 0.7F ), .Position = InCasterPosition, .Surface = White } );
        Scene.CameraPosition       = Maths::FVec3f{ 0.0F, 6.0F, 0.0F };
        Scene.Environment          = MakeDarkEnvironment();
        Scene.Environment.SunColor = Maths::FVec3f{ 2.0F };
        /** INFO: The screen shows the world X axis from right to left: the shadow falls toward its negative side. */
        Scene.Environment.SunDirection = Maths::FVec3f{ 1.0F, 1.0F, 0.0F }.Normalize();
        return Scene;
    }

    /* */

    /** @brief Luminance of the floor in the shadow and beside it. */
    [[nodiscard]] TPair<Float32, Float32> ReadShadowAndLit ( const TVector<Byte> &InReadback ) noexcept
    {
        const TSpan<const Byte> Pixels{ InReadback.data(), InReadback.size() };
        return { Luminance( ReadPixelRgb( Pixels, ShadowColumn, TestExtentSize / 2U ) ),
                 Luminance( ReadPixelRgb( Pixels, LitColumn, TestExtentSize / 2U ) ) };
    }

    /** @brief A white square seen from above, turned so that its edges cross the pixel rows obliquely. */
    [[nodiscard]] FRasterScene MakeEdgeScene ( const EAntiAliasingMethod InMethod, const UInt32 InSamples = 4U ) noexcept
    {
        FRasterScene Scene;
        Scene.Environment = MakeDarkEnvironment();
        Scene.Objects.push_back(
            { .Mesh = MakePlaneMesh( 0.8F ), .Surface = MakeEmissiveSurface( Maths::FVec3f{ 1.0F } ), .Yaw = 0.3F } );
        Scene.AntiAliasing.Method  = InMethod;
        Scene.AntiAliasing.Samples = InSamples;
        Scene.Frames               = InMethod == EAntiAliasingMethod::TAA ? 24ULL : 3ULL;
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
                const Float32 Value = Luminance( ReadPixelRgb( { InReadback.data(), InReadback.size() }, Column, Row ) );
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
        LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( { Image.data(), Image.size() }, 2U, 2U ) ) < 0.02F );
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
    const TSpan<const Byte> Pixels{ Image.data(), Image.size() };
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( Pixels, LeftColumn, TestExtentSize / 2U ) ) < 0.02F );
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( Pixels, RightColumn, TestExtentSize / 2U ) ) > 0.7F );
}

LUMEN_INTEGRATION_TEST( FAntiAliasing_OpenGL, FxaaLeavesWhatIsDrawnOverTheImageAsItIs )
{
    FRasterScene Scene = MakeEdgeScene( EAntiAliasingMethod::None );
    Scene.bOverlay     = true;

    const TVector<Byte> Plain    = RenderRasterScene( Scene );
    Scene.AntiAliasing.Method    = EAntiAliasingMethod::FXAA;
    const TVector<Byte> Filtered = RenderRasterScene( Scene );

    /**
     * INFO: Above the square the background is uniform: only the overlay, and its straight edge, is there.
     */
    for ( UInt32 Column = 0U; Column < TestExtentSize; ++Column )
    {
        const Maths::FVec3f Expected = ReadPixelRgb( { Plain.data(), Plain.size() }, Column, 2U );
        CheckNear( ReadPixelRgb( { Filtered.data(), Filtered.size() }, Column, 2U ), Expected, 0.009F );
    }
}

LUMEN_INTEGRATION_TEST( FAntiAliasing_OpenGL, TheMethodChangesWhileRunning )
{
    for ( const EAntiAliasingMethod Method : { EAntiAliasingMethod::MSAA, EAntiAliasingMethod::FXAA, EAntiAliasingMethod::TAA } )
    {
        FRasterScene Scene            = MakeEdgeScene( EAntiAliasingMethod::None );
        FAntiAliasingSettings Changed = Scene.AntiAliasing;
        Changed.Method                = Method;
        Scene.LiveAntiAliasing        = TOptional<FAntiAliasingSettings>{ Changed };

        EAntiAliasingMethod Active = EAntiAliasingMethod::None;
        LUMEN_CHECK_TRUE( MeasureEdges( RenderRasterScene( Scene, &Active ) ).Pixels > 0U );
        LUMEN_CHECK_EQ( Active, Method );

        /**
         * INFO: And back: nothing of the previous method stays.
         */
        FRasterScene Back           = MakeEdgeScene( Method );
        FAntiAliasingSettings Plain = Back.AntiAliasing;
        Plain.Method                = EAntiAliasingMethod::None;
        Back.LiveAntiAliasing       = TOptional<FAntiAliasingSettings>{ Plain };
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
        FRasterScene Scene     = MakeShadowScene( { 0.0F, 1.1F, 0.0F } );
        Scene.Shadows.Cascades = Cascades;

        const auto [Shadowed, Lit] = ReadShadowAndLit( RenderRasterScene( Scene ) );
        LUMEN_CHECK_TRUE( Lit > 0.5F );
        LUMEN_CHECK_TRUE( Shadowed < Lit * 0.25F );
    }
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, ShadowsAreSwitchedAndResizedWhileRunning )
{
    FRasterScene Scene     = MakeShadowScene( { 0.0F, 1.1F, 0.0F } );
    Scene.Shadows.bEnabled = false;

    const auto [Unshadowed, Reference] = ReadShadowAndLit( RenderRasterScene( Scene ) );
    LUMEN_CHECK( Maths::IsEqual( Unshadowed, Reference, 0.02F ) );

    Scene.LiveShadows          = TOptional<FShadowSettings>{ FShadowSettings{ .Resolution = 512U, .Cascades = 2U } };
    const auto [Shadowed, Lit] = ReadShadowAndLit( RenderRasterScene( Scene ) );
    LUMEN_CHECK_TRUE( Shadowed < Lit * 0.25F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, ShadowsStopAtTheShadowDistance )
{
    FRasterScene Scene     = MakeShadowScene( { 0.0F, 1.1F, 0.0F } );
    Scene.Shadows.Distance = 3.0F;

    const auto [Shadowed, Lit] = ReadShadowAndLit( RenderRasterScene( Scene ) );
    LUMEN_CHECK( Maths::IsEqual( Shadowed, Lit, 0.02F ) );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, ACasterFarTowardTheSunStillShadows )
{
    /** INFO: Well past every cascade on the sun side: only depth clamping keeps it in the map. */
    FRasterScene Scene     = MakeShadowScene( { 40.0F, 41.1F, 0.0F } );
    Scene.Shadows.Distance = 8.0F;

    const auto [Shadowed, Lit] = ReadShadowAndLit( RenderRasterScene( Scene ) );
    LUMEN_CHECK_TRUE( Shadowed < Lit * 0.25F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, AnalyticLambertMatchesSunIrradiance )
{
    constexpr Maths::FVec3f Albedo{ 0.6F, 0.4F, 0.2F };
    constexpr Maths::FVec3f SunIrradiance{ 2.0F, 2.0F, 2.0F };

    FRasterScene Scene;
    Scene.Objects.push_back( { .Mesh    = MakePlaneMesh( 12.0F ),
                               .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Albedo, .Roughness = 1.0F } } } );
    Scene.Environment              = MakeDarkEnvironment();
    Scene.Environment.SunDirection = Maths::FVec3f{ 0.0F, 1.0F, 0.0F };
    Scene.Environment.SunColor     = SunIrradiance;

    /** INFO: The same expectation as the path tracer: both light a Lambert surface by the same irradiance. */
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
    Scene.Objects.push_back( { .Mesh    = MakePlaneMesh( 12.0F ),
                               .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Albedo, .Roughness = 1.0F } } } );
    Scene.Environment = MakeDarkEnvironment();
    Scene.UniformSky  = TOptional<Maths::FVec3f>{ Maths::FVec3f{ SkyRadianceValue } };

    const Maths::FVec3f Expected = ( Albedo * ( 1.0F - Specular ) + Maths::FVec3f{ Specular } ) * SkyRadianceValue;
    CheckNear( ReadCenter( RenderRasterScene( Scene ) ), ExpectedDisplayColor( Expected ), 0.03F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, MirrorSphereReflectsSunDisc )
{
    FRasterScene Scene;
    Scene.Objects.push_back( { .Mesh    = MakeSphereMesh( 1.0F, 32U, 16U ),
                               .Surface = TOptional<FSurfaceDesc>{
                                   FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 1.0F }, .Metallic = 1.0F, .Roughness = 0.0F } } } );
    Scene.CameraPosition                  = Maths::FVec3f{ 0.0F, 0.0F, 3.0F };
    Scene.CameraTarget                    = Maths::FVec3f{ 0.0F, 0.0F, 0.0F };
    Scene.Environment                     = MakeDarkEnvironment();
    Scene.Environment.SunDirection        = Maths::FVec3f{ 0.0F, 0.0F, 1.0F };
    Scene.Environment.SunCosAngularRadius = 0.99F;
    Scene.Environment.SunColor            = Maths::FVec3f{ 5.0F };

    const TVector<Byte> Readback = RenderRasterScene( Scene );
    LUMEN_CHECK_TRUE( Luminance( ReadCenter( Readback ) ) > 0.7F );
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( { Readback.data(), Readback.size() }, 2U, 2U ) ) < 0.02F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, NearestSurfaceHidesTheOtherWhateverTheDrawOrder )
{
    const FRasterObject Near{
        .Mesh = MakePlaneMesh( 0.5F ), .Position = { 0.0F, 1.0F, 0.0F }, .Surface = MakeEmissiveSurface( { 0.0F, 1.0F, 0.0F } ) };
    const FRasterObject Far{ .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeEmissiveSurface( { 1.0F, 0.0F, 0.0F } ) };

    for ( const Bool bNearFirst : { true, false } )
    {
        FRasterScene Scene;
        Scene.Environment = MakeDarkEnvironment();
        Scene.Objects.push_back( bNearFirst ? Near : Far );
        Scene.Objects.push_back( bNearFirst ? Far : Near );

        const TVector<Byte> Readback = RenderRasterScene( Scene );
        const Maths::FVec3f Center   = ReadCenter( Readback );
        const Maths::FVec3f Corner   = ReadPixelRgb( { Readback.data(), Readback.size() }, 2U, 2U );
        LUMEN_CHECK_TRUE( Center.Y > 0.5F and Center.X < 0.05F );
        LUMEN_CHECK_TRUE( Corner.X > 0.5F and Corner.Y < 0.05F );
    }
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, ShaderMaterialIsDrawnUnlitAndDepthTestedAgainstSurfaces )
{
    /** INFO: Half resolution: the depth the shader material is tested against is the upscaled one. */
    for ( const Float32 RenderScale : { 1.0F, 0.5F } )
    {
        for ( const Bool bAbove : { true, false } )
        {
            FRasterScene Scene;
            Scene.Environment = MakeDarkEnvironment();
            Scene.RenderScale = RenderScale;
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

    const FRasterObject Floor{ .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeBlackEmitter( Maths::FVec3f{ 1.0F } ) };
    const FRasterObject Lower{
        .Mesh = MakePlaneMesh( 10.0F ), .Position = { 0.0F, 0.5F, 0.0F }, .Surface = MakeGlassSurface( LowerTint ) };
    const FRasterObject Upper{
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
    Scene.CameraPosition = Maths::FVec3f{ 0.0F, 1.0F, 1.0F };
    Scene.CameraTarget   = Maths::FVec3f{ 0.0F };
    Scene.UniformSky.Reset();
    Scene.Environment                     = MakeDarkEnvironment();
    Scene.Environment.SunDirection        = Maths::FVec3f{ 0.0F, -0.935F, -0.354F };
    Scene.Environment.SunCosAngularRadius = 0.99F;
    Scene.Environment.SunColor            = Maths::FVec3f{ 0.5F };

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
    Scene.CameraPosition = Maths::FVec3f{ 0.0F, 4.0F, 0.0F };
    Scene.Environment    = MakeDarkEnvironment();
    Scene.Objects.push_back(
        { .Mesh    = MakePlaneMesh( 12.0F ),
          .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ Albedo }, .Roughness = 1.0F } } } );
    Scene.Objects.push_back( { .Mesh     = MakeSphereMesh( Radius ),
                               .Position = { SideOffset, Height, 0.0F },
                               .Surface  = MakeBlackEmitter( Maths::FVec3f{ Radiance } ) } );

    const TVector<Byte> Readback = RenderRasterScene( Scene );
    const TSpan<const Byte> Pixels{ Readback.data(), Readback.size() };

    Float32 Previous = 1.0F;
    for ( const UInt32 Column : Columns )
    {
        const Float32 Value = Luminance( ReadPixelRgb( Pixels, Column, TestExtentSize / 2U ) );
        LUMEN_CHECK_TRUE( Value > 0.02F and Value < Previous );
        Previous = Value;
    }

    /**
     * INFO: A small sphere light sends a Lambert surface albedo * L * R^2 * h / d^3.
     */
    const Float32 Distance = Maths::Sqrt( SideOffset * SideOffset + Height * Height );
    const Float32 Expected =
        Albedo * ( 1.0F - Specular ) * Radiance * Radius * Radius * Height / ( Distance * Distance * Distance );
    CheckNear( ReadPixelRgb( Pixels, AnalyticColumn, TestExtentSize / 2U ), ExpectedDisplayColor( Maths::FVec3f{ Expected } ),
               0.04F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, SkyFillsThePixelsNoSurfaceCovers )
{
    FRasterScene Scene;
    Scene.CameraPosition = Maths::FVec3f{ 0.0F, 1.0F, 0.0F };
    Scene.CameraTarget   = Maths::FVec3f{ 0.0F, 1.2F, -1.0F };
    Scene.UniformSky.Reset();
    Scene.Environment.Generation = 1ULL;

    const TVector<Byte> Readback = RenderRasterScene( Scene );
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( { Readback.data(), Readback.size() }, 32U, 2U ) ) > 0.02F );
    LUMEN_CHECK_TRUE( Luminance( ReadPixelRgb( { Readback.data(), Readback.size() }, 32U, 61U ) ) > 0.02F );
}

LUMEN_INTEGRATION_TEST( FRasterPass_OpenGL, ResizeRecreatesTheTargets )
{
    FRasterScene Scene;
    Scene.Environment = MakeDarkEnvironment();
    Scene.StartSide   = TestExtentSize / 2U;
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 10.0F ), .Surface = MakeEmissiveSurface( { 1.0F, 0.0F, 0.0F } ) } );

    const TVector<Byte> Readback = RenderRasterScene( Scene );
    const Maths::FVec3f Corner   = ReadPixelRgb( { Readback.data(), Readback.size() }, TestExtentSize - 2U, TestExtentSize - 2U );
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
        Scene.AntiAliasing.Method    = InMethod;
        Scene.Frames                 = InFrames;
        const TVector<Byte> Readback = RenderRasterScene( Scene );
        UInt32 Count                 = 0U;
        for ( UInt32 Row = 0U; Row < TestExtentSize; ++Row )
        {
            for ( UInt32 Column = 0U; Column < TestExtentSize; ++Column )
            {
                const Maths::FVec3f Color = ReadPixelRgb( { Readback.data(), Readback.size() }, Column, Row );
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
    Scene.bCamera = false;
    Scene.UniformSky.Emplace( Maths::FVec3f{ 0.5F } );

    Scene.AntiAliasing.Method = EAntiAliasingMethod::None;
    const Maths::FVec3f Sky   = ReadCenter( RenderRasterScene( Scene ) );
    LUMEN_CHECK_TRUE( Luminance( Sky ) > 0.1F );

    Scene.AntiAliasing.Method = EAntiAliasingMethod::TAA;
    Scene.Frames              = 8ULL;
    CheckNear( ReadCenter( RenderRasterScene( Scene ) ), Sky, 0.02F );
}

} // namespace Lumen
