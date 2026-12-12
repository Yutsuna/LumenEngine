/**
 * @file PathTracingBenchmarks.cpp
 * @brief Wall-clock 720p 1-spp benchmark of the OpenGL path tracing pass at demo scene complexity.
 */

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>

#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>

#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogPathTracingBenchmark, "PathTracingBenchmark" );

} // namespace

namespace Lumen
{

namespace
{

    struct FBenchMesh final
    {
        TVector<Maths::FVec3f> Positions;
        TVector<Maths::FVec3f> Normals;
        TVector<UInt32> Indices;
    };

    [[nodiscard]] FBenchMesh MakePlane ( const Float32 InHalfExtent ) noexcept
    {
        FBenchMesh Mesh;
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

    [[nodiscard]] FBenchMesh MakeSphere ( const Float32 InRadius, const UInt32 InSlices, const UInt32 InStacks ) noexcept
    {
        FBenchMesh Mesh;
        for ( UInt32 Stack = 0U; Stack <= InStacks; ++Stack )
        {
            const Float32 Phi    = ( static_cast<Float32>( Stack ) / static_cast<Float32>( InStacks ) ) * Maths::Pi<Float32>;
            const Float32 SinPhi = Maths::Sin( Phi );
            const Float32 CosPhi = Maths::Cos( Phi );
            for ( UInt32 Slice = 0U; Slice <= InSlices; ++Slice )
            {
                const Float32 Theta =
                    ( static_cast<Float32>( Slice ) / static_cast<Float32>( InSlices ) ) * Maths::TwoPi<Float32>;
                const Maths::FVec3f Normal{ SinPhi * Maths::Cos( Theta ), CosPhi, SinPhi * Maths::Sin( Theta ) };
                Mesh.Normals.push_back( Normal );
                Mesh.Positions.push_back( Normal * InRadius );
            }
        }
        const UInt32 Stride = InSlices + 1U;
        for ( UInt32 Stack = 0U; Stack < InStacks; ++Stack )
        {
            for ( UInt32 Slice = 0U; Slice < InSlices; ++Slice )
            {
                const UInt32 First  = Stack * Stride + Slice;
                const UInt32 Second = First + Stride;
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

    LUMEN_MACRO_BENCHMARK( FPathTracing_OpenGL, Render720p1SppDemoComplexity )
    {
        const auto Module = RHIOpenGL::CreateRHIOpenGLModule();
        LUMEN_ASSERT( Module.HasValue() );
        const auto Device = ( *Module )->CreateDevice( RHI::FRHIDeviceDesc{} );
        LUMEN_ASSERT( Device.HasValue() );

        const FBenchMesh Floor  = MakePlane( 20.0F );
        const FBenchMesh Sphere = MakeSphere( 0.85F, 32U, 16U );

        constexpr FRenderGeometryId FloorGeo{ 1ULL };
        constexpr FRenderGeometryId SphereGeo{ 2ULL };
        constexpr FRenderMaterialId FloorMat{ 10ULL };
        constexpr FRenderMaterialId MetalMat{ 11ULL };
        constexpr FRenderMaterialId GlassMat{ 12ULL };
        constexpr FRenderMaterialId EmissiveMat{ 13ULL };

        TVector<FRenderTransformRecord> Transforms;
        TVector<FRenderMeshRecord> Meshes;
        Transforms.push_back( { .ProxyId = FRenderProxyId{ 1ULL }, .Flags = ERenderTransformFlags::Visible } );
        Transforms.push_back( { .ProxyId = FRenderProxyId{ 2ULL }, .Flags = ERenderTransformFlags::Visible } );
        Meshes.push_back( { .ProxyId        = FRenderProxyId{ 2ULL },
                            .GeometryId     = FloorGeo,
                            .MaterialId     = FloorMat,
                            .TransformIndex = 1ULL,
                            .Flags          = ERenderMeshFlags::Visible } );

        const FRenderMaterialId SphereMats[3] = { MetalMat, GlassMat, EmissiveMat };
        for ( UInt32 PropIndex = 0U; PropIndex < 4U; ++PropIndex )
        {
            const FRenderProxyId ProxyId{ static_cast<UInt64>( PropIndex + 3U ) };
            const Float32 XOffset = static_cast<Float32>( PropIndex ) * 2.1F - 3.15F;
            Transforms.push_back( { .ProxyId        = ProxyId,
                                    .WorldTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ XOffset, 0.9F, 0.0F } ),
                                    .Flags          = ERenderTransformFlags::Visible } );
            Meshes.push_back( { .ProxyId        = ProxyId,
                                .GeometryId     = SphereGeo,
                                .MaterialId     = SphereMats[PropIndex % 3U],
                                .TransformIndex = static_cast<USize>( PropIndex + 2U ),
                                .Flags          = ERenderMeshFlags::Visible } );
        }

        const FRenderCameraRecord Camera{
            .ProxyId    = FRenderProxyId{ 1ULL },
            .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 2.8F, 7.2F }, Maths::FVec3f{ 0.0F, 0.9F, 0.0F },
                                                   Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
            .Projection = Maths::FMat4x4f::Perspective( 45.0F * Maths::DegToRad<Float32>, 1280.0F / 720.0F, 0.1F, 100.0F ),
            .Flags      = ERenderCameraFlags::Active,
        };

        FRenderSnapshotStream Stream(
            { .TransformCapacity = 16ULL, .MeshCapacity = 16ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_ASSERT( Extractor
                          .Publish( { .WorldId    = 75001ULL,
                                      .FrameIndex = 1ULL,
                                      .Transforms = { Transforms.data(), Transforms.size() },
                                      .Meshes     = { Meshes.data(), Meshes.size() },
                                      .Cameras    = { &Camera, 1ULL } } )
                          .HasValue() );

        FRenderer Renderer;
        LUMEN_ASSERT( Renderer
                          .RegisterGeometry( { .Id        = FloorGeo,
                                               .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                               .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                               .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } )
                          .HasValue() );
        LUMEN_ASSERT( Renderer
                          .RegisterGeometry( { .Id        = SphereGeo,
                                               .Positions = { Sphere.Positions.data(), Sphere.Positions.size() },
                                               .Normals   = { Sphere.Normals.data(), Sphere.Normals.size() },
                                               .Indices   = { Sphere.Indices.data(), Sphere.Indices.size() } } )
                          .HasValue() );
        LUMEN_ASSERT( Renderer
                          .RegisterMaterial( { .Id      = FloorMat,
                                               .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{
                                                   .BaseColor = Maths::FVec3f{ 0.7F }, .Roughness = 0.85F } } } )
                          .HasValue() );
        LUMEN_ASSERT( Renderer
                          .RegisterMaterial(
                              { .Id      = MetalMat,
                                .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{
                                    .BaseColor = Maths::FVec3f{ 0.9F, 0.7F, 0.35F }, .Metallic = 1.0F, .Roughness = 0.2F } } } )
                          .HasValue() );
        LUMEN_ASSERT(
            Renderer
                .RegisterMaterial(
                    { .Id      = GlassMat,
                      .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{
                          .BaseColor = Maths::FVec3f{ 0.95F }, .Roughness = 0.0F, .Transmission = 1.0F, .IOR = 1.5F } } } )
                .HasValue() );
        LUMEN_ASSERT( Renderer
                          .RegisterMaterial(
                              { .Id      = EmissiveMat,
                                .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 1.0F },
                                                                                  .Emission  = Maths::FVec3f{ 1.0F, 0.8F, 0.5F },
                                                                                  .EmissionStrength = 4.0F } } } )
                          .HasValue() );

        const FRendererDesc Desc{
            .SnapshotStream  = &Stream,
            .Extent          = { 1280U, 720U, 1U },
            .Backend         = ERendererBackend::OpenGL,
            .CommandCapacity = 16ULL,
            .Technique       = ERenderTechnique::PathTracing,
            .PathTracing = { .MaxBounces = 8U, .TargetSamples = 0U, .RenderScale = 1.0F, .Exposure = 1.0F, .bAccumulate = false },
            .ProxyCapacity = 16ULL,
            .AssetCapacity = 16ULL,
        };
        LUMEN_ASSERT( StartWithTestDevice( Renderer, *Device, Desc ).HasValue() );
        LUMEN_LOG_DISPLAY( LogPathTracingBenchmark, "Benchmarking 720p 1 spp path tracing on adapter '{}'.",
                           Renderer.GetDeviceName() );

        UInt64 FrameIndex = 0ULL;
        for ( auto _ : State )
        {
            ++FrameIndex;
            while ( not Renderer.RequestRender( FrameIndex ).HasValue() )
            {
                Renderer.SwapStatusBuffers();
            }
            while ( true )
            {
                Renderer.SwapStatusBuffers();
                const FRenderFrameStatus &Status = Renderer.GetStatus();
                if ( Status.LastConsumedFrame >= FrameIndex and Status.LastSubmittedTimeline > 0ULL )
                {
                    Benchmarks::DoNotOptimize( Status.DrawCallCount );
                    break;
                }
            }
        }

        Renderer.RequestStop();
        Renderer.Join();
    }

} // namespace

} // namespace Lumen
