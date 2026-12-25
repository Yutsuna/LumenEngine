/**
 * @file OpenGLFrameBenchmarks.cpp
 * @brief Wall-clock 720p benchmarks of the raster and path tracing techniques on one scene of demo complexity.
 */

#include <Integration/Frame/OpenGLSceneSession.hpp>

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>
#include <Thread/Thread.hpp>

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogFrameBenchmark, "FrameBenchmark" );

} // namespace

namespace Lumen
{

namespace
{

    /** @brief A floor and four spheres, of metal, glass and light, under the default daylight. */
    [[nodiscard]] Tests::FScene MakeDemoScene ()
    {
        const TOptional<FSurfaceDesc> Metal{
            FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.9F, 0.7F, 0.35F }, .Metallic = 1.0F, .Roughness = 0.2F } };
        const TOptional<FSurfaceDesc> Glass{
            FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.95F }, .Roughness = 0.0F, .Transmission = 1.0F, .IOR = 1.5F } };
        const TOptional<FSurfaceDesc> Light{ FSurfaceDesc{
            .BaseColor = Maths::FVec3f{ 1.0F }, .Emission = Maths::FVec3f{ 1.0F, 0.8F, 0.5F }, .EmissionStrength = 4.0F } };

        Tests::FScene Scene;
        Scene.Camera.Emplace(
            Tests::FSceneCamera{ .Position = { 0.0F, 2.8F, 7.2F }, .Target = { 0.0F, 0.9F, 0.0F }, .FieldOfView = 45.0F } );
        Scene.UniformSky.Reset();
        Scene.Objects.push_back(
            { .Mesh = Tests::MakePlaneMesh( 20.0F ), .Surface = Tests::MakeMatteSurface( Maths::FVec3f{ 0.7F }, 0.85F ) } );

        Float32 XOffset = -3.15F;
        for ( const TOptional<FSurfaceDesc> &Surface : { Metal, Glass, Light, Metal } )
        {
            Scene.Objects.push_back(
                { .Mesh = Tests::MakeSphereMesh( 0.85F, 32U, 16U ), .Position = { XOffset, 0.9F, 0.0F }, .Surface = Surface } );
            XOffset += 2.1F;
        }
        return Scene;
    }

    /* */

    /**
     * @brief Measures the time between two frames of the demo scene at 720p, in steady state.
     * @details Frames are counted over a window instead of timing the completion of one: the completion of a frame is only
     *          published by the next one, which is a full frame whose cost would then be billed to the first. A window of
     *          consecutive frames bills exactly the interval the engine sustains with one frame in flight.
     *          The polls yield instead of sleeping: a sleep would bill the tick of the system timer as frame time.
     *          Any failure throws, which the harness reports: a benchmark never hangs nor measures nothing in silence.
     */
    void MeasureFrames ( Benchmarks::FBenchmarkState &InOutState,
                         const ERenderTechnique InTechnique,
                         const FRenderSettings &InSettings )
    {
        /**
         * INFO: A raster frame is several times shorter: it takes more of them for the clocks of the GPU to settle and for the
         *       noise of a window to stay small.
         */
        const UInt64 FramesPerIteration = InTechnique == ERenderTechnique::PathTracing ? 32ULL : 256ULL;
        const UInt64 WarmupFrames       = FramesPerIteration / 4ULL;

        FRendererDesc Desc   = Tests::MakeSessionDesc( InTechnique, InSettings );
        Desc.Extent          = { 1280U, 720U, 1U };
        Desc.CommandCapacity = 16ULL;
        Tests::FSceneSession Session( MakeDemoScene(), Desc );

        const auto CompleteFrames = [&Session] ( const UInt64 InCount )
        {
            const UInt64 Target = Session.GetStatus().LastCompletedTimeline + InCount;
            Session.Pump(
                [Target] ( const FRenderFrameStatus &InStatus ) noexcept -> Bool
            {
                Benchmarks::DoNotOptimize( InStatus.LastCompletedTimeline );
                return InStatus.LastCompletedTimeline >= Target;
            }, [] () noexcept
            {
                FThread::Yield();
            } );
        };

        /**
         * INFO: The first frames upload the scene and warm the pipelines, which is not the cost of a frame.
         */
        CompleteFrames( WarmupFrames );
        const FRenderFrameStatus Before = Session.GetStatus();

        InOutState.SetItemsPerIteration( FramesPerIteration );
        for ( auto _ : InOutState )
        {
            CompleteFrames( FramesPerIteration );
        }

        /**
         * INFO: The method asked and the one applied may differ, and the time of the GPU alone tells what a frame costs from
         *       what the loop around it does.
         */
        const FRenderFrameStatus &After = Session.GetStatus();
        const UInt64 TimedFrames        = After.GpuTimedFrameCount - Before.GpuTimedFrameCount;
        const Float64 GpuNanoseconds    = static_cast<Float64>( After.GpuBusyNanoseconds - Before.GpuBusyNanoseconds );
        LUMEN_LOG_DISPLAY( LogFrameBenchmark, "{}, {}: GPU {:.3f} ms per frame over {} frames, {:.1f} MiB of video memory.",
                           Meta::EnumName( InTechnique ), Meta::EnumName( After.ActiveAntiAliasing ),
                           TimedFrames > 0ULL ? GpuNanoseconds / static_cast<Float64>( TimedFrames ) * 1.0e-6 : 0.0, TimedFrames,
                           static_cast<Float64>( After.VideoMemoryBytes ) / ( 1024.0 * 1024.0 ) );
    }

    /* */

    LUMEN_MACRO_BENCHMARK( FPathTracing_OpenGL, Render720p1SppDemoComplexity )
    {
        MeasureFrames( State, ERenderTechnique::PathTracing,
                       { .PathTracing = { .MaxBounces = 8U, .TargetSamples = 0U, .bAccumulate = false } } );
    }

    LUMEN_MACRO_BENCHMARK( FRaster_OpenGL, Render720pWithoutAntiAliasing )
    {
        MeasureFrames( State, ERenderTechnique::Raster, { .AntiAliasing = { .Method = EAntiAliasingMethod::None } } );
    }

    LUMEN_MACRO_BENCHMARK( FRaster_OpenGL, Render720pFxaa )
    {
        MeasureFrames( State, ERenderTechnique::Raster, { .AntiAliasing = { .Method = EAntiAliasingMethod::FXAA } } );
    }

    /** NOTE: The argument is the number of samples per pixel. */
    LUMEN_MACRO_BENCHMARK_ARGS( FRaster_OpenGL, Render720pMsaa, 2, 4, 8 )
    {
        MeasureFrames(
            State, ERenderTechnique::Raster,
            { .AntiAliasing = { .Method = EAntiAliasingMethod::MSAA, .Samples = static_cast<UInt32>( State.GetArgument() ) } } );
    }

    LUMEN_MACRO_BENCHMARK( FRaster_OpenGL, Render720pTaa )
    {
        MeasureFrames( State, ERenderTechnique::Raster, { .AntiAliasing = { .Method = EAntiAliasingMethod::TAA } } );
    }

} // namespace

} // namespace Lumen
