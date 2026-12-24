/**
 * @file OpenGLSceneProbes.hpp
 * @brief Scene meshes, compiled shader sets, frame pumps and pixel probes shared by the OpenGL frame tests.
 */

#pragma once

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>

#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <Filesystem/Path.hpp>
#include <HAL/PlatformTime.hpp>
#include <Maths/Scalar.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

#include <cmath>
#include <utility>

namespace Lumen
{

namespace Tests
{

    constexpr UInt32 TestExtentSize = 64U;
    /** @brief Stall budget for GPU frame waits: on a cold cache llvmpipe compiles the PT kernels on first use. */
    constexpr Float64 SampleWaitTimeoutSeconds = 60.0;

    struct FSimpleMeshData final
    {
        TVector<Maths::FVec3f> Positions;
        TVector<Maths::FVec3f> Normals;
        TVector<UInt32> Indices;
    };

    [[nodiscard]] inline FSimpleMeshData MakePlaneMesh ( const Float32 InHalfExtent ) noexcept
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

    [[nodiscard]] inline FSimpleMeshData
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

    [[nodiscard]] inline Maths::FVec3f ExpectedDisplayColor ( const Maths::FVec3f &InLinearRadiance,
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

    [[nodiscard]] inline Maths::FVec3f ReadPixelRgb ( TSpan<const Byte> InReadback, const UInt32 InX, const UInt32 InY ) noexcept
    {
        const USize Offset = ( static_cast<USize>( InY ) * TestExtentSize + static_cast<USize>( InX ) ) * 4ULL;
        const auto ToFloat = [] ( const Byte InByte ) noexcept -> Float32
        {
            return static_cast<Float32>( InByte ) / 255.0F;
        };
        return { ToFloat( InReadback[Offset] ), ToFloat( InReadback[Offset + 1ULL] ), ToFloat( InReadback[Offset + 2ULL] ) };
    }

    [[nodiscard]] inline Float32 Luminance ( const Maths::FVec3f &InColor ) noexcept
    {
        return 0.2126F * InColor.X + 0.7152F * InColor.Y + 0.0722F * InColor.Z;
    }

    /** @brief Starts the renderer on the test device; a refusal fails the test with the reason the driver or the RHI gave. */
    inline void
    StartOrReport ( FRenderer &InOutRenderer, const TSharedRef<RHI::IRHIDevice> &InDevice, const FRendererDesc &InDesc )
    {
        const TExpected<void, FRendererError> Started = StartWithTestDevice( InOutRenderer, InDevice, InDesc );
        LUMEN_CHECK_MSG( Started.HasValue(), Started ? FString{} : FString( Started.Error().Message ) );
    }

    /**
     * INFO: Re-request the pending frame index on every poll: a still-running previous frame drops
     *       the command (backpressure), so the fresh request is what re-arms the render thread's
     *       completion probe. Serializing on LastConsumedFrame before requesting the next frame
     *       would interlock both threads (the forward OpenGL test uses the same re-request shape).
     */
    inline void RenderTargetSamples ( FRenderer &InRenderer, const UInt64 InTargetSamples )
    {
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + SampleWaitTimeoutSeconds;
        UInt64 NextFrameIndex  = 1ULL;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            static_cast<void>( InRenderer.RequestRender( NextFrameIndex ) );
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
            if ( Status.LastConsumedFrame >= NextFrameIndex )
            {
                ++NextFrameIndex;
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        LUMEN_CHECK_MSG( false, "OpenGL path tracing samples did not complete in time." );
    }

    [[nodiscard]] inline TSharedRef<RHI::IRHIDevice> CreateOpenGLTestDevice ()
    {
        const auto Module = RHIOpenGL::CreateRHIOpenGLModule();
        LUMEN_CHECK_HAS_VALUE( Module );
        const auto Device = ( *Module )->CreateDevice( RHI::FRHIDeviceDesc{} );
        LUMEN_CHECK_HAS_VALUE( Device );
        return *Device;
    }

    /** @brief Loader of the Lumen/ tree packaged beside this test binary (build-time copy). */
    [[nodiscard]] inline FShaderProgramLoader MakePackagedShaderLoader ()
    {
        const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
        LUMEN_CHECK( ExecutableDirectory );

        FShaderProgramLoaderConfig Config;
        Config.SearchRoots.push_back( ExecutableDirectory->ToString() );
        return FShaderProgramLoader( std::move( Config ) );
    }

    /* */

    /**
     * INFO: The packaged Lumen/ tree sits beside this test binary (build-time copy). The loader
     *       scans the programs directory, classifies stages by reflected bindings and compiles
     *       them through FShaderCompiler — no shader filename is ever named in this file.
     *       Compiled once and shared by every OpenGL test of this binary.
     */
    [[nodiscard]] inline const FRenderPathTracingShaderSet &GetPathTracingShaders ()
    {
        static const FRenderPathTracingShaderSet Shaders = [] () -> FRenderPathTracingShaderSet
        {
            FShaderProgramLoader Loader = MakePackagedShaderLoader();
            FPathTracingProgramDesc Program;
            Program.Name                             = "PathTracing";
            Program.ProgramsDirectory                = "Lumen/PathTracing/Programs";
            const FPathTracingShaderSetResult Result = Loader.LoadPathTracingShaderSet( Program );
            if ( not Result ) [[unlikely]]
            {
                FString Message = "Path tracing shader set failed to compile: ";
                Message += Result.Error().Message;
                LUMEN_CHECK_MSG( false, Message );
            }
            return **Result;
        }();
        return Shaders;
    }

    /* */

    /** @brief Raster programs of the packaged Lumen/ tree, compiled once and shared by every test of this binary. */
    [[nodiscard]] inline const FRenderRasterShaderSet &GetRasterShaders ()
    {
        static const FRenderRasterShaderSet Shaders = [] () -> FRenderRasterShaderSet
        {
            FShaderProgramLoader Loader = MakePackagedShaderLoader();
            FRasterProgramDesc Program;
            Program.Name                        = "Raster";
            const FRasterShaderSetResult Result = Loader.LoadRasterShaderSet( Program );
            if ( not Result ) [[unlikely]]
            {
                FString Message = "Raster shader set failed to compile: ";
                Message += Result.Error().Message;
                LUMEN_CHECK_MSG( false, Message );
            }
            return **Result;
        }();
        return Shaders;
    }

} // namespace Tests

} // namespace Lumen
