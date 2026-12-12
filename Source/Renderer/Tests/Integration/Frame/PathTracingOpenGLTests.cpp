/**
 * @file PathTracingOpenGLTests.cpp
 * @brief Headless OpenGL 64x64 radiometric and robustness tests for the path tracing pass.
 */

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/Execution/RendererSession.hpp>

#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <HAL/PlatformTime.hpp>
#include <Maths/Scalar.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>
#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

#include <cmath>
#include <cstddef>

namespace Lumen
{

namespace
{

    constexpr UInt32 TestExtentSize = 64U;

    struct FSimpleMeshData final
    {
        TVector<Maths::FVec3f> Positions;
        TVector<Maths::FVec3f> Normals;
        TVector<UInt32> Indices;
    };

    [[nodiscard]] FSimpleMeshData MakePlaneMesh ( const Float32 InHalfExtent ) noexcept
    {
        FSimpleMeshData Mesh;
        Mesh.Positions = {
            Maths::FVec3f{ -InHalfExtent, 0.0F, -InHalfExtent },
            Maths::FVec3f{ InHalfExtent, 0.0F, -InHalfExtent },
            Maths::FVec3f{ InHalfExtent, 0.0F, InHalfExtent },
            Maths::FVec3f{ -InHalfExtent, 0.0F, InHalfExtent },
        };
        Mesh.Normals = {
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
        };
        Mesh.Indices = { 0U, 2U, 1U, 0U, 3U, 2U };
        return Mesh;
    }

    [[nodiscard]] FSimpleMeshData
    MakeSphereMesh ( const Float32 InRadius, const UInt32 InSlices = 24U, const UInt32 InStacks = 12U ) noexcept
    {
        FSimpleMeshData Mesh;
        for ( UInt32 Stack = 0U; Stack <= InStacks; ++Stack )
        {
            const Float32 V      = static_cast<Float32>( Stack ) / static_cast<Float32>( InStacks );
            const Float32 Phi    = V * Maths::Pi<Float32>;
            const Float32 SinPhi = Maths::Sin( Phi );
            const Float32 CosPhi = Maths::Cos( Phi );

            for ( UInt32 Slice = 0U; Slice <= InSlices; ++Slice )
            {
                const Float32 U        = static_cast<Float32>( Slice ) / static_cast<Float32>( InSlices );
                const Float32 Theta    = U * Maths::TwoPi<Float32>;
                const Float32 CosTheta = Maths::Cos( Theta );
                const Float32 SinTheta = Maths::Sin( Theta );

                const Maths::FVec3f Normal{ SinPhi * CosTheta, CosPhi, SinPhi * SinTheta };
                Mesh.Normals.push_back( Normal );
                Mesh.Positions.push_back( Normal * InRadius );
            }
        }

        const UInt32 RingStride = InSlices + 1U;
        for ( UInt32 Stack = 0U; Stack < InStacks; ++Stack )
        {
            for ( UInt32 Slice = 0U; Slice < InSlices; ++Slice )
            {
                const UInt32 First  = Stack * RingStride + Slice;
                const UInt32 Second = First + RingStride;

                Mesh.Indices.push_back( First );
                Mesh.Indices.push_back( Second );
                Mesh.Indices.push_back( First + 1U );

                Mesh.Indices.push_back( Second );
                Mesh.Indices.push_back( Second + 1U );
                Mesh.Indices.push_back( First + 1U );
            }
        }
        return Mesh;
    }

    [[nodiscard]] Maths::FVec3f ExpectedDisplayColor ( const Maths::FVec3f &InLinearRadiance,
                                                       const Float32 InExposure = 1.0F ) noexcept
    {
        const auto TonemapChannel = [] ( const Float32 InValue ) noexcept -> Float32
        {
            const Float32 Radiance = Maths::Max( InValue, 0.0F );
            return Maths::Clamp(
                ( Radiance * ( 2.51F * Radiance + 0.03F ) ) / ( Radiance * ( 2.43F * Radiance + 0.59F ) + 0.14F ), 0.0F, 1.0F );
        };
        const auto ToSrgbChannel = [] ( const Float32 InLinear ) noexcept -> Float32
        {
            if ( InLinear <= 0.0031308F )
            {
                return InLinear * 12.92F;
            }
            return 1.055F * std::pow( InLinear, 1.0F / 2.4F ) - 0.055F;
        };

        return Maths::FVec3f{
            ToSrgbChannel( TonemapChannel( InLinearRadiance.X * InExposure ) ),
            ToSrgbChannel( TonemapChannel( InLinearRadiance.Y * InExposure ) ),
            ToSrgbChannel( TonemapChannel( InLinearRadiance.Z * InExposure ) ),
        };
    }

    [[nodiscard]] Maths::FVec3f ReadPixelRgb ( TSpan<const Byte> InReadback, const UInt32 InX, const UInt32 InY ) noexcept
    {
        const USize Offset = ( static_cast<USize>( InY ) * TestExtentSize + static_cast<USize>( InX ) ) * 4ULL;
        const auto ToFloat = [] ( const Byte InByte ) noexcept -> Float32
        {
            return static_cast<Float32>( std::to_integer<UInt8>( InByte ) ) / 255.0F;
        };
        return { ToFloat( InReadback[Offset] ), ToFloat( InReadback[Offset + 1ULL] ), ToFloat( InReadback[Offset + 2ULL] ) };
    }

    [[nodiscard]] Float32 Luminance ( const Maths::FVec3f &InColor ) noexcept
    {
        return 0.2126F * InColor.X + 0.7152F * InColor.Y + 0.0722F * InColor.Z;
    }

    void RenderTargetSamples ( FRenderer &InRenderer, const UInt64 InTargetSamples )
    {
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 8.0;
        UInt64 NextFrameIndex  = 1ULL;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            InRenderer.SwapStatusBuffers();
            const FRenderFrameStatus &Status = InRenderer.GetStatus();
            if ( Status.Result == ERenderFrameResult::RHIError or Status.Result == ERenderFrameResult::GraphError or
                 Status.Result == ERenderFrameResult::CapacityExceeded )
            {
                break;
            }
            if ( Status.ExtensionFrameCount >= InTargetSamples and Status.ReadbackByteCount > 0ULL )
            {
                return;
            }
            if ( NextFrameIndex == 1ULL or Status.LastConsumedFrame >= NextFrameIndex - 1ULL )
            {
                if ( InRenderer.RequestRender( NextFrameIndex ).HasValue() )
                {
                    ++NextFrameIndex;
                }
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        LUMEN_CHECK_MSG( false, "OpenGL path tracing samples did not complete in time." );
    }

    [[nodiscard]] TSharedPtr<RHI::IRHIDevice> CreateOpenGLTestDevice ()
    {
        const auto Module = RHIOpenGL::CreateRHIOpenGLModule();
        LUMEN_CHECK_HAS_VALUE( Module );
        const auto Device = ( *Module )->CreateDevice( RHI::FRHIDeviceDesc{} );
        LUMEN_CHECK_HAS_VALUE( Device );
        return *Device;
    }

} // namespace

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, SphereCastsDarkerShadowOnSunlitFloor )
{
    const TSharedPtr<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
    const FSimpleMeshData Floor              = MakePlaneMesh( 10.0F );
    const FSimpleMeshData Sphere             = MakeSphereMesh( 0.7F );

    constexpr FRenderGeometryId FloorGeo{ 1ULL };
    constexpr FRenderGeometryId SphereGeo{ 2ULL };
    constexpr FRenderMaterialId FloorMat{ 10ULL };
    constexpr FRenderMaterialId SphereMat{ 11ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId FloorProxy{ 2ULL };
    constexpr FRenderProxyId SphereProxy{ 3ULL };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 3.0F, 3.6F }, Maths::FVec3f{ 0.0F, 0.0F, 0.2F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 50.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = FloorProxy, .WorldTransform = Maths::FMat4x4f::Identity(), .Flags = ERenderTransformFlags::Visible },
        { .ProxyId        = SphereProxy,
          .WorldTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 0.0F, 1.1F, 0.0F } ),
          .Flags          = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Meshes[] = {
        { .ProxyId        = FloorProxy,
          .GeometryId     = FloorGeo,
          .MaterialId     = FloorMat,
          .TransformIndex = 1ULL,
          .Flags          = ERenderMeshFlags::Visible },
        { .ProxyId        = SphereProxy,
          .GeometryId     = SphereGeo,
          .MaterialId     = SphereMat,
          .TransformIndex = 2ULL,
          .Flags          = ERenderMeshFlags::Visible },
    };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ Meshes },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                        .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                        .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                        .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = SphereGeo,
                                                        .Positions = { Sphere.Positions.data(), Sphere.Positions.size() },
                                                        .Normals   = { Sphere.Normals.data(), Sphere.Normals.size() },
                                                        .Indices   = { Sphere.Indices.data(), Sphere.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id      = FloorMat,
          .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.85F }, .Roughness = 1.0F } } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id = SphereMat,
          .Surface =
              TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.8F, 0.2F, 0.2F }, .Roughness = 0.8F } } } ) );

    FRenderEnvironment Env;
    Env.SunDirection  = Maths::FVec3f{ 0.0F, 1.0F, 0.0F };
    Env.SunColor      = Maths::FVec3f{ 4.0F, 4.0F, 4.0F };
    Env.CloudCoverage = 0.0F;
    Env.Generation    = 1ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );
    FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, Maths::FVec3f{ 0.02F } );

    const FRendererDesc Desc{
        .SnapshotStream = &Stream,
        .Extent         = { TestExtentSize, TestExtentSize, 1U },
        .Backend        = ERendererBackend::OpenGL,
        .Technique      = ERenderTechnique::PathTracing,
        .PathTracing    = { .MaxBounces = 4U, .TargetSamples = 16U },
        .ProxyCapacity  = 8ULL,
        .AssetCapacity  = 8ULL,
        .Readback       = { TestExtentSize * TestExtentSize * 4ULL },
    };
    LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, StaticCastSharedRef<RHI::IRHIDevice>( Device ), Desc ) );

    RenderTargetSamples( Renderer, 16ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );

    /**
     * INFO: Foreground center-bottom sits inside the overhead shadow beneath the sphere, while
     *       far-left and far-right floor pixels sit in direct sunlight.
     */
    const Float32 ShadowLuma = Luminance( ReadPixelRgb( *Readback, 32U, 18U ) );
    const Float32 LitLeft    = Luminance( ReadPixelRgb( *Readback, 6U, 18U ) );
    const Float32 LitRight   = Luminance( ReadPixelRgb( *Readback, 58U, 18U ) );
    LUMEN_CHECK_TRUE( ShadowLuma < LitLeft * 0.5F );
    LUMEN_CHECK_TRUE( ShadowLuma < LitRight * 0.5F );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, VarianceDecaysAcrossAccumulatedSamples )
{
    const TSharedPtr<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
    const FSimpleMeshData Floor              = MakePlaneMesh( 12.0F );

    constexpr FRenderGeometryId FloorGeo{ 1ULL };
    constexpr FRenderMaterialId FloorMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId FloorProxy{ 2ULL };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 2.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, 0.01F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 60.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = FloorProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = FloorProxy,
                                  .GeometryId     = FloorGeo,
                                  .MaterialId     = FloorMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                        .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                        .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                        .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id      = FloorMat,
          .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.85F }, .Roughness = 1.0F } } } ) );

    FRenderEnvironment Env;
    Env.SunColor      = Maths::FVec3f{ 0.0F };
    Env.CloudCoverage = 0.6F;
    Env.Generation    = 1ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );

    const FRendererDesc Desc{
        .SnapshotStream = &Stream,
        .Extent         = { TestExtentSize, TestExtentSize, 1U },
        .Backend        = ERendererBackend::OpenGL,
        .Technique      = ERenderTechnique::PathTracing,
        .PathTracing    = { .MaxBounces = 2U, .TargetSamples = 32U },
        .ProxyCapacity  = 4ULL,
        .AssetCapacity  = 4ULL,
        .Readback       = { TestExtentSize * TestExtentSize * 4ULL },
    };
    LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, StaticCastSharedRef<RHI::IRHIDevice>( Device ), Desc ) );

    const auto ComputeCenterVariance = [] ( TSpan<const Byte> InReadback ) noexcept -> Float32
    {
        Float32 Mean = 0.0F;
        for ( UInt32 Y = 16U; Y < 48U; ++Y )
        {
            for ( UInt32 X = 16U; X < 48U; ++X )
            {
                Mean += Luminance( ReadPixelRgb( InReadback, X, Y ) );
            }
        }
        Mean /= static_cast<Float32>( 32U * 32U );

        Float32 Variance = 0.0F;
        for ( UInt32 Y = 16U; Y < 48U; ++Y )
        {
            for ( UInt32 X = 16U; X < 48U; ++X )
            {
                const Float32 Diff = Luminance( ReadPixelRgb( InReadback, X, Y ) ) - Mean;
                Variance += Diff * Diff;
            }
        }
        return Variance / static_cast<Float32>( 32U * 32U );
    };

    RenderTargetSamples( Renderer, 1ULL );
    const auto FirstReadback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( FirstReadback );
    const Float32 VarianceAtOne = ComputeCenterVariance( *FirstReadback );

    RenderTargetSamples( Renderer, 24ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto FinalReadback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( FinalReadback );
    const Float32 VarianceAtMany = ComputeCenterVariance( *FinalReadback );
    LUMEN_CHECK_TRUE( VarianceAtOne > 0.0F );
    LUMEN_CHECK_TRUE( VarianceAtMany < VarianceAtOne * 0.25F );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, WhiteFurnaceConvergesToUniformSky )
{
    const TSharedPtr<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
    const FSimpleMeshData Floor              = MakePlaneMesh( 12.0F );

    constexpr FRenderGeometryId FloorGeo{ 1ULL };
    constexpr FRenderMaterialId WhiteMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId FloorProxy{ 2ULL };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 3.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, 0.01F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 60.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = FloorProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = FloorProxy,
                                  .GeometryId     = FloorGeo,
                                  .MaterialId     = WhiteMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                        .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                        .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                        .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id      = WhiteMat,
          .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 1.0F }, .Roughness = 1.0F } } } ) );

    constexpr Maths::FVec3f UniformSky{ 0.5F, 0.5F, 0.5F };
    FRenderEnvironment Env;
    Env.SunColor      = Maths::FVec3f{ 0.0F };
    Env.CloudCoverage = 0.0F;
    Env.Generation    = 1ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );
    FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, UniformSky );

    const FRendererDesc Desc{
        .SnapshotStream = &Stream,
        .Extent         = { TestExtentSize, TestExtentSize, 1U },
        .Backend        = ERendererBackend::OpenGL,
        .Technique      = ERenderTechnique::PathTracing,
        .PathTracing    = { .MaxBounces = 4U, .TargetSamples = 16U },
        .ProxyCapacity  = 4ULL,
        .AssetCapacity  = 4ULL,
        .Readback       = { TestExtentSize * TestExtentSize * 4ULL },
    };
    LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, StaticCastSharedRef<RHI::IRHIDevice>( Device ), Desc ) );

    RenderTargetSamples( Renderer, 16ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );

    const Maths::FVec3f Center   = ReadPixelRgb( *Readback, 32U, 32U );
    const Maths::FVec3f Expected = ExpectedDisplayColor( UniformSky );
    LUMEN_CHECK( Maths::IsEqual( Center.X, Expected.X, 0.05F ) );
    LUMEN_CHECK( Maths::IsEqual( Center.Y, Expected.Y, 0.05F ) );
    LUMEN_CHECK( Maths::IsEqual( Center.Z, Expected.Z, 0.05F ) );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, AnalyticLambertMatchesSunIrradiance )
{
    const TSharedPtr<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
    const FSimpleMeshData Floor              = MakePlaneMesh( 12.0F );

    constexpr FRenderGeometryId FloorGeo{ 1ULL };
    constexpr FRenderMaterialId LambertMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId FloorProxy{ 2ULL };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 3.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, 0.01F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 60.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = FloorProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = FloorProxy,
                                  .GeometryId     = FloorGeo,
                                  .MaterialId     = LambertMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    constexpr Maths::FVec3f Albedo{ 0.6F, 0.4F, 0.2F };
    constexpr Maths::FVec3f SunIrradiance{ 2.0F, 2.0F, 2.0F };

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                        .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                        .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                        .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id = LambertMat, .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Albedo, .Roughness = 1.0F } } } ) );

    FRenderEnvironment Env;
    Env.SunDirection  = Maths::FVec3f{ 0.0F, 1.0F, 0.0F };
    Env.SunColor      = SunIrradiance;
    Env.CloudCoverage = 0.0F;
    Env.Generation    = 1ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );
    FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, Maths::FVec3f{ 0.0F } );

    const FRendererDesc Desc{
        .SnapshotStream = &Stream,
        .Extent         = { TestExtentSize, TestExtentSize, 1U },
        .Backend        = ERendererBackend::OpenGL,
        .Technique      = ERenderTechnique::PathTracing,
        .PathTracing    = { .MaxBounces = 4U, .TargetSamples = 16U },
        .ProxyCapacity  = 4ULL,
        .AssetCapacity  = 4ULL,
        .Readback       = { TestExtentSize * TestExtentSize * 4ULL },
    };
    LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, StaticCastSharedRef<RHI::IRHIDevice>( Device ), Desc ) );

    RenderTargetSamples( Renderer, 16ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );

    const Maths::FVec3f LinearExpected = ( Albedo * SunIrradiance ) * ( 1.0F / Maths::Pi<Float32> );
    const Maths::FVec3f Expected       = ExpectedDisplayColor( LinearExpected );
    const Maths::FVec3f Center         = ReadPixelRgb( *Readback, 32U, 32U );
    LUMEN_CHECK( Maths::IsEqual( Center.X, Expected.X, 0.04F ) );
    LUMEN_CHECK( Maths::IsEqual( Center.Y, Expected.Y, 0.04F ) );
    LUMEN_CHECK( Maths::IsEqual( Center.Z, Expected.Z, 0.04F ) );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, MirrorSphereReflectsSunDisc )
{
    const TSharedPtr<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
    const FSimpleMeshData Sphere             = MakeSphereMesh( 1.0F, 32U, 16U );

    constexpr FRenderGeometryId SphereGeo{ 1ULL };
    constexpr FRenderMaterialId MirrorMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId SphereProxy{ 2ULL };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 0.0F, 3.0F }, Maths::FVec3f{ 0.0F, 0.0F, 0.0F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 55.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = SphereProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = SphereProxy,
                                  .GeometryId     = SphereGeo,
                                  .MaterialId     = MirrorMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = SphereGeo,
                                                        .Positions = { Sphere.Positions.data(), Sphere.Positions.size() },
                                                        .Normals   = { Sphere.Normals.data(), Sphere.Normals.size() },
                                                        .Indices   = { Sphere.Indices.data(), Sphere.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE(
        Renderer.RegisterMaterial( { .Id      = MirrorMat,
                                     .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{
                                         .BaseColor = Maths::FVec3f{ 1.0F }, .Metallic = 1.0F, .Roughness = 0.0F } } } ) );

    FRenderEnvironment Env;
    Env.SunDirection        = Maths::FVec3f{ 0.0F, 0.0F, 1.0F };
    Env.SunCosAngularRadius = 0.99F;
    Env.SunColor            = Maths::FVec3f{ 5.0F, 5.0F, 5.0F };
    Env.CloudCoverage       = 0.0F;
    Env.Generation          = 1ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );
    FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, Maths::FVec3f{ 0.0F } );

    const FRendererDesc Desc{
        .SnapshotStream = &Stream,
        .Extent         = { TestExtentSize, TestExtentSize, 1U },
        .Backend        = ERendererBackend::OpenGL,
        .Technique      = ERenderTechnique::PathTracing,
        .PathTracing    = { .MaxBounces = 4U, .TargetSamples = 8U },
        .ProxyCapacity  = 4ULL,
        .AssetCapacity  = 4ULL,
        .Readback       = { TestExtentSize * TestExtentSize * 4ULL },
    };
    LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, StaticCastSharedRef<RHI::IRHIDevice>( Device ), Desc ) );

    RenderTargetSamples( Renderer, 8ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );

    const Maths::FVec3f Center = ReadPixelRgb( *Readback, 32U, 32U );
    const Maths::FVec3f Corner = ReadPixelRgb( *Readback, 2U, 2U );
    LUMEN_CHECK_TRUE( Luminance( Center ) > 0.7F );
    LUMEN_CHECK_TRUE( Luminance( Corner ) < 0.02F );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, DegenerateTriangleProducesNoNaNOrCrash )
{
    const TSharedPtr<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();

    constexpr FRenderGeometryId MeshGeo{ 1ULL };
    constexpr FRenderMaterialId MeshMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId MeshProxy{ 2ULL };

    /**
     * INFO: Combines valid background geometry, a zero-area collinear needle and a tiny sliver whose
     *       Möller-Trumbore determinant falls below the shader determinant floor.
     */
    const TArray<Maths::FVec3f, 8U> Positions{
        Maths::FVec3f{ -4.0F, -4.0F, -2.0F }, Maths::FVec3f{ 4.0F, -4.0F, -2.0F },  Maths::FVec3f{ 4.0F, 4.0F, -2.0F },
        Maths::FVec3f{ -4.0F, 4.0F, -2.0F },  Maths::FVec3f{ 0.0F, 0.0F, 0.0F },    Maths::FVec3f{ 1.0F, 0.0F, 0.0F },
        Maths::FVec3f{ 2.0F, 0.0F, 0.0F },    Maths::FVec3f{ 0.0F, 1.0e-8F, 0.0F },
    };
    const TArray<UInt32, 12U> Indices{
        0U, 1U, 2U, 0U, 2U, 3U, 4U, 5U, 6U, 4U, 5U, 7U,
    };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 0.0F, 4.0F }, Maths::FVec3f{ 0.0F, 0.0F, 0.0F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 55.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = MeshProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = MeshProxy,
                                  .GeometryId     = MeshGeo,
                                  .MaterialId     = MeshMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry(
        { .Id = MeshGeo, .Positions = { Positions.data(), Positions.size() }, .Indices = { Indices.data(), Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id = MeshMat,
          .Surface =
              TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.6F, 0.8F, 0.6F }, .Roughness = 0.8F } } } ) );

    const FRendererDesc Desc{
        .SnapshotStream = &Stream,
        .Extent         = { TestExtentSize, TestExtentSize, 1U },
        .Backend        = ERendererBackend::OpenGL,
        .Technique      = ERenderTechnique::PathTracing,
        .PathTracing    = { .MaxBounces = 4U, .TargetSamples = 4U },
        .ProxyCapacity  = 4ULL,
        .AssetCapacity  = 4ULL,
        .Readback       = { TestExtentSize * TestExtentSize * 4ULL },
    };
    LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, StaticCastSharedRef<RHI::IRHIDevice>( Device ), Desc ) );

    RenderTargetSamples( Renderer, 4ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );
    LUMEN_CHECK_EQ( Readback->size(), static_cast<USize>( TestExtentSize ) * TestExtentSize * 4ULL );

    const Maths::FVec3f Center = ReadPixelRgb( *Readback, 32U, 32U );
    LUMEN_CHECK_TRUE( Luminance( Center ) > 0.05F );
}

} // namespace Lumen
