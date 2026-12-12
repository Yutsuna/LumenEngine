/**
 * @file PathTracingBenchmarks.cpp
 * @brief Wall-clock 720p 1-spp benchmark of the OpenGL path tracing pass at demo scene complexity.
 */

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>

#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <Filesystem/Path.hpp>
#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>
#include <Meta/Reflection.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>

#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>

#include <format>
#include <stdexcept>
#include <utility>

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

                /**
                 * INFO: Counter-clockwise seen from the outside (engine winding contract): the geometric
                 *       normal of every triangle points out of the sphere.
                 */
                Mesh.Indices.push_back( First );
                Mesh.Indices.push_back( First + 1U );
                Mesh.Indices.push_back( Second );

                Mesh.Indices.push_back( Second );
                Mesh.Indices.push_back( First + 1U );
                Mesh.Indices.push_back( Second + 1U );
            }
        }
        return Mesh;
    }

    /**
     * INFO: The packaged Lumen/ tree sits beside this benchmark binary (build-time copy). The
     *       loader scans the programs directory and compiles the stages through FShaderCompiler —
     *       no shader filename is ever named here.
     * INFO: Setup failures throw: the benchmark harness records a thrown std::exception as the
     *       benchmark failure (a macro benchmark must never hang or silently measure nothing,
     *       and LUMEN_ASSERT is compiled out in the optimized build this benchmark exists for).
     */
    [[nodiscard]] FRenderPathTracingShaderSet LoadPathTracingShaders ()
    {
        const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
        if ( not ExecutableDirectory.HasValue() )
        {
            throw std::runtime_error( "cannot locate the benchmark executable directory" );
        }

        FShaderProgramLoaderConfig Config;
        Config.SearchRoots.push_back( ExecutableDirectory->ToString() );

        FShaderProgramLoader Loader( std::move( Config ) );
        FPathTracingProgramDesc Program;
        Program.Name                             = "PathTracing";
        Program.ProgramsDirectory                = "Lumen/PathTracing/Programs";
        const FPathTracingShaderSetResult Result = Loader.LoadPathTracingShaderSet( Program );
        if ( not Result )
        {
            throw std::runtime_error( std::format( "path tracing shader set failed to compile: {}",
                                                   Result.Error().Message ) );
        }
        return **Result;
    }

    LUMEN_MACRO_BENCHMARK( FPathTracing_OpenGL, Render720p1SppDemoComplexity )
    {
        const auto Module = RHIOpenGL::CreateRHIOpenGLModule();
        if ( not Module )
        {
            throw std::runtime_error( std::format( "OpenGL module creation failed: {}", Module.Error().Message ) );
        }
        const auto Device = ( *Module )->CreateDevice( RHI::FRHIDeviceDesc{} );
        if ( not Device )
        {
            throw std::runtime_error( std::format( "OpenGL device creation failed: {}", Device.Error().Message ) );
        }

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
        const auto Published = Extractor.Publish( { .WorldId    = 75001ULL,
                                                    .FrameIndex = 1ULL,
                                                    .Transforms = { Transforms.data(), Transforms.size() },
                                                    .Meshes     = { Meshes.data(), Meshes.size() },
                                                    .Cameras    = { &Camera, 1ULL } } );
        if ( not Published )
        {
            throw std::runtime_error(
                std::format( "scene publication failed: {}", Meta::EnumName( Published.Error().Code ) ) );
        }

        FRenderer Renderer;
        const auto RegisteredFloor = Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                                  .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                                  .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                                  .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } );
        if ( not RegisteredFloor )
        {
            throw std::runtime_error( std::format( "floor geometry registration failed: {}",
                                                   RegisteredFloor.Error().Message ) );
        }
        const auto RegisteredSphere =
            Renderer.RegisterGeometry( { .Id        = SphereGeo,
                                         .Positions = { Sphere.Positions.data(), Sphere.Positions.size() },
                                         .Normals   = { Sphere.Normals.data(), Sphere.Normals.size() },
                                         .Indices   = { Sphere.Indices.data(), Sphere.Indices.size() } } );
        if ( not RegisteredSphere )
        {
            throw std::runtime_error( std::format( "sphere geometry registration failed: {}",
                                                   RegisteredSphere.Error().Message ) );
        }
        const auto RegisteredFloorMaterial = Renderer.RegisterMaterial(
            { .Id      = FloorMat,
              .Shaders = {},
              .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.7F }, .Roughness = 0.85F } } } );
        if ( not RegisteredFloorMaterial )
        {
            throw std::runtime_error( std::format( "floor material registration failed: {}",
                                                   RegisteredFloorMaterial.Error().Message ) );
        }
        const auto RegisteredMetalMaterial = Renderer.RegisterMaterial(
            { .Id      = MetalMat,
              .Shaders = {},
              .Surface = TOptional<FSurfaceDesc>{
                  FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.9F, 0.7F, 0.35F }, .Metallic = 1.0F, .Roughness = 0.2F } } } );
        if ( not RegisteredMetalMaterial )
        {
            throw std::runtime_error( std::format( "metal material registration failed: {}",
                                                   RegisteredMetalMaterial.Error().Message ) );
        }
        const auto RegisteredGlassMaterial = Renderer.RegisterMaterial(
            { .Id      = GlassMat,
              .Shaders = {},
              .Surface = TOptional<FSurfaceDesc>{
                  FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.95F }, .Roughness = 0.0F, .Transmission = 1.0F, .IOR = 1.5F } } } );
        if ( not RegisteredGlassMaterial )
        {
            throw std::runtime_error( std::format( "glass material registration failed: {}",
                                                   RegisteredGlassMaterial.Error().Message ) );
        }
        const auto RegisteredEmissiveMaterial = Renderer.RegisterMaterial(
            { .Id      = EmissiveMat,
              .Shaders = {},
              .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor        = Maths::FVec3f{ 1.0F },
                                                                .Emission         = Maths::FVec3f{ 1.0F, 0.8F, 0.5F },
                                                                .EmissionStrength = 4.0F } } } );
        if ( not RegisteredEmissiveMaterial )
        {
            throw std::runtime_error( std::format( "emissive material registration failed: {}",
                                                   RegisteredEmissiveMaterial.Error().Message ) );
        }

        const FRendererDesc Desc{
            .SnapshotStream  = &Stream,
            .Extent          = { 1280U, 720U, 1U },
            .NativeWindow    = {},
            .Backend         = ERendererBackend::OpenGL,
            .CommandCapacity = 16ULL,
            .Shaders         = {},
            .Technique       = ERenderTechnique::PathTracing,
            .PathTracing = { .MaxBounces = 8U, .TargetSamples = 0U, .RenderScale = 1.0F, .Exposure = 1.0F, .bAccumulate = false },
            .ProxyCapacity      = 16ULL,
            .AssetCapacity      = 16ULL,
            /**
             * INFO: A headless frame without presenter is only ever promoted out of Enqueued by the
             *       readback map (MapReadback sets ReadbackReady) — Completed requires a synchronous
             *       IsComplete, which a real GPU path tracing frame never satisfies. The readback is
             *       therefore the observable completion edge, same contract as the OpenGL tests.
             */
            .Readback           = { 1280ULL * 720ULL * 4ULL },
            .Feature            = {},
            .PathTracingShaders = LoadPathTracingShaders(),
        };
        const auto Started = StartWithTestDevice( Renderer, *Device, Desc );
        if ( not Started )
        {
            throw std::runtime_error( std::format( "renderer failed to start: {}", Started.Error().Message ) );
        }
        LUMEN_LOG_DISPLAY( LogPathTracingBenchmark, "Benchmarking 720p 1 spp path tracing on adapter '{}'.",
                           Renderer.GetDeviceName() );

        UInt64 FrameIndex = 0ULL;
        for ( auto _ : State )
        {
            ++FrameIndex;
            /**
             * INFO: Re-request the frame on every poll: a still-running previous frame drops the
             *       command, and the fresh request is what re-arms the render thread's completion
             *       probe. One benchmark iteration ends when a frame fully completes.
             * INFO: The spin is bounded: a frame that neither completes nor reports an error within
             *       the deadline is a named failure, never a silent hang (asserts are compiled out in
             *       the optimized build this benchmark exists for).
             */
            const Float64 FrameDeadlineSeconds = HAL::FPlatformTime::Seconds() + 120.0;
            while ( true )
            {
                static_cast<void>( Renderer.RequestRender( FrameIndex ) );
                Renderer.SwapStatusBuffers();
                const FRenderFrameStatus &Status = Renderer.GetStatus();
                if ( Status.Result == ERenderFrameResult::Completed or Status.Result == ERenderFrameResult::ReadbackReady )
                {
                    Benchmarks::DoNotOptimize( Status.DrawCallCount );
                    break;
                }
                if ( Status.Result == ERenderFrameResult::RHIError or Status.Result == ERenderFrameResult::GraphError or
                     Status.Result == ERenderFrameResult::CapacityExceeded )
                {
                    throw std::runtime_error( std::format( "path tracing frame {} failed: {}", FrameIndex,
                                                           Meta::EnumName( Status.Result ) ) );
                }
                if ( HAL::FPlatformTime::Seconds() > FrameDeadlineSeconds )
                {
                    throw std::runtime_error( std::format( "path tracing frame {} neither completed nor errored within 120 s",
                                                           FrameIndex ) );
                }
                HAL::FPlatformTime::Sleep( 0.001 );
            }
        }

        Renderer.RequestStop();
        Renderer.Join();
    }

} // namespace

} // namespace Lumen
