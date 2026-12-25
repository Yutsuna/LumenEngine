/**
 * @file RasterOpenGLTests.cpp
 * @brief Headless OpenGL image tests of the raster pass of the Surface materials.
 */

#include <Renderer/Execution/RendererSession.hpp>

#include <Integration/Frame/ForwardTestShaders.hpp>
#include <Integration/Frame/OpenGLSceneProbes.hpp>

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

    [[nodiscard]] TVector<Byte> RenderRasterScene ( const FRasterScene &InScene )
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

            Transforms.push_back( { .ProxyId        = Proxy,
                                    .WorldTransform = Maths::FMat4x4f::Translate( Object.Position ),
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
        LUMEN_CHECK_HAS_VALUE(
            Extractor.Publish( { .WorldId    = 1ULL,
                                 .FrameIndex = 1ULL,
                                 .Transforms = TSpan<const FRenderTransformRecord>{ Transforms.data(), Transforms.size() },
                                 .Meshes     = TSpan<const FRenderMeshRecord>{ Meshes.data(), Meshes.size() },
                                 .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

        LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( InScene.Environment ) );
        FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, InScene.UniformSky );

        FRendererDesc Desc;
        Desc.SnapshotStream   = &Stream;
        Desc.Extent           = { InScene.StartSide, InScene.StartSide, 1U };
        Desc.Backend          = ERendererBackend::OpenGL;
        Desc.CommandCapacity  = 64ULL;
        Desc.ProxyCapacity    = 8ULL;
        Desc.AssetCapacity    = 8ULL;
        Desc.Readback         = { TestExtentSize * TestExtentSize * 4ULL };
        Desc.RasterShaders    = GetRasterShaders();
        Desc.Settings.Image   = { .RenderScale = InScene.RenderScale };
        Desc.Settings.Shadows = InScene.Shadows;
        StartOrReport( Renderer, Device, Desc );

        if ( InScene.StartSide != TestExtentSize )
        {
            LUMEN_CHECK_HAS_VALUE( Renderer.RequestResize( { TestExtentSize, TestExtentSize, 1U } ) );
        }
        PumpRasterFrame( Renderer, 3ULL );
        if ( InScene.LiveShadows )
        {
            FRenderSettings Settings = Desc.Settings;
            Settings.Shadows         = *InScene.LiveShadows;
            LUMEN_CHECK_HAS_VALUE( Renderer.RequestSettings( Settings ) );
            /** INFO: The readback of a frame asked after the request, so that it is one drawn with the new settings. */
            Renderer.SwapStatusBuffers();
            PumpRasterFrame( Renderer, Renderer.GetStatus().LastConsumedFrame + 3ULL );
        }
        LUMEN_CHECK_TRUE( Renderer.DrainAssetFailures().empty() );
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

} // namespace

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

} // namespace Lumen
