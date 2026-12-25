/**
 * @file OpenGLSceneProbes.hpp
 * @brief Scene meshes, OpenGL device, compiled shader sets and pixel probes shared by the OpenGL frame tests and benchmarks.
 */

#pragma once

#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <Filesystem/Path.hpp>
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

    /**
     * @struct FSimpleMeshData
     * @brief Vertices and triangles of one mesh; without colors it is drawn white, without normals by its faces.
     */
    struct FSimpleMeshData final
    {
        TVector<Maths::FVec3f> Positions;
        TVector<Maths::FVec3f> Normals;
        TVector<UInt32> Indices;
        TVector<Maths::FVec3f> Colors{};

        [[nodiscard]] friend Bool operator==( const FSimpleMeshData &, const FSimpleMeshData & ) = default;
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

    [[nodiscard]] inline Maths::FVec3f ReadCenter ( const TSpan<const Byte> InReadback ) noexcept
    {
        return ReadPixelRgb( InReadback, TestExtentSize / 2U, TestExtentSize / 2U );
    }

    inline void CheckNear ( const Maths::FVec3f &InColor, const Maths::FVec3f &InExpected, const Float32 InTolerance )
    {
        LUMEN_CHECK( Maths::IsEqual( InColor.X, InExpected.X, InTolerance ) );
        LUMEN_CHECK( Maths::IsEqual( InColor.Y, InExpected.Y, InTolerance ) );
        LUMEN_CHECK( Maths::IsEqual( InColor.Z, InExpected.Z, InTolerance ) );
    }

    [[nodiscard]] inline Float32 Luminance ( const Maths::FVec3f &InColor ) noexcept
    {
        return 0.2126F * InColor.X + 0.7152F * InColor.Y + 0.0722F * InColor.Z;
    }

    [[nodiscard]] inline TSharedRef<RHI::IRHIDevice> CreateOpenGLTestDevice ()
    {
        const auto Module = RHIOpenGL::CreateRHIOpenGLModule();
        LUMEN_CHECK_HAS_VALUE( Module );
        const auto Device = ( *Module )->CreateDevice( RHI::FRHIDeviceDesc{} );
        LUMEN_CHECK_HAS_VALUE( Device );
        return *Device;
    }

    /** @brief Loader of the Lumen/ tree packaged beside the running program (build-time copy). */
    [[nodiscard]] inline FShaderProgramLoader MakePackagedShaderLoader ()
    {
        const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
        LUMEN_CHECK( ExecutableDirectory );

        FShaderProgramLoaderConfig Config;
        Config.SearchRoots.push_back( ExecutableDirectory->ToString() );
        return FShaderProgramLoader( std::move( Config ) );
    }

    /* */

    /** @brief Path tracing programs of the packaged Lumen/ tree, compiled once and shared by the whole program. */
    [[nodiscard]] inline const FRenderPathTracingShaderSet &GetPathTracingShaders ()
    {
        static const FRenderPathTracingShaderSet Shaders = [] () -> FRenderPathTracingShaderSet
        {
            const FPathTracingShaderSetResult Result = MakePackagedShaderLoader().LoadPathTracingShaderSet();
            LUMEN_CHECK_MSG( Result.HasValue(), Result ? FString{} : FString( Result.Error().Message ) );
            return **Result;
        }();
        return Shaders;
    }

    /* */

    /** @brief Raster programs of the packaged Lumen/ tree, compiled once and shared by the whole program. */
    [[nodiscard]] inline const FRenderRasterShaderSet &GetRasterShaders ()
    {
        static const FRenderRasterShaderSet Shaders = [] () -> FRenderRasterShaderSet
        {
            const FRasterShaderSetResult Result = MakePackagedShaderLoader().LoadRasterShaderSet();
            LUMEN_CHECK_MSG( Result.HasValue(), Result ? FString{} : FString( Result.Error().Message ) );
            return **Result;
        }();
        return Shaders;
    }

} // namespace Tests

} // namespace Lumen
