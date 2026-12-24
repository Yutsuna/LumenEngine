/**
 * @file OpenGLDrawCommandTests.cpp
 * @brief The arguments of direct and indirect draws and dispatches, read back from a real GL device.
 */

#include "OpenGLRenderFixture.hpp"

#include <Algo/Equal.hpp>

#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Bindings/RHIBindingLayoutDesc.hpp>
#include <RHI/Bindings/RHIBindingWrite.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/RHIComputePipelineDesc.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>

#include <Tests/UnitTest.hpp>

#include <cstring>
#include <format>

namespace Lumen
{

namespace
{

    using namespace RHI;
    using namespace RHIOpenGL::Tests;

    constexpr UInt32 TargetSize = 16U;

    /** @brief A point on the pixel whose coordinates are the sum of a vertex and of an instance attribute. */
    constexpr FStringView VertexSource = R"(#version 460 core
layout( location = 0 ) in vec2 VertexPixel;
layout( location = 1 ) in vec2 InstancePixel;
void main ()
{
    gl_Position = vec4( ( VertexPixel + InstancePixel + 0.5 ) / 8.0 - 1.0, 0.0, 1.0 );
}
)";
    constexpr FStringView PixelSource  = R"(#version 460 core
layout( location = 0 ) out vec4 Result;
void main ()
{
    Result = vec4( 1.0 );
}
)";
    constexpr FStringView CountSource  = R"(#version 460 core
layout( local_size_x = 1 ) in;
layout( std430, binding = 0 ) buffer Counter { uint Invocations; };
void main ()
{
    atomicAdd( Invocations, 1u );
}
)";

    struct FPixel final
    {
        Float32 X = 0.0F;
        Float32 Y = 0.0F;
    };

    /** @brief Vertex N is on column N, and instance N on row 4 * N: the lit pixels tell which ones were drawn. */
    constexpr FPixel Vertices[]  = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 2.0F, 0.0F }, { 3.0F, 0.0F } };
    constexpr FPixel Instances[] = { { 0.0F, 0.0F }, { 0.0F, 4.0F }, { 0.0F, 8.0F } };
    constexpr UInt16 Indices[]   = { 0U, 1U, 2U };

    /** @return The rank of a pixel, from the lowest row up. */
    constexpr UInt32 PixelAt ( const UInt32 InVertex, const UInt32 InInstance ) noexcept
    {
        return InInstance * 4U * TargetSize + InVertex;
    }

    /** @brief The buffers, the target and the pipeline shared by every draw. */
    class FDrawFixture final
    {
    public:

        FDrawFixture ()
            : Render( TargetSize ), Color( Render.MakeTarget( ERHIFormat::RGBA8Unorm ) ),
              VertexBuffer( Render.MakeBuffer( AsBytes( TSpan<const FPixel>( Vertices ) ), ERHIResourceUsage::VertexBuffer ) ),
              InstanceBuffer( Render.MakeBuffer( AsBytes( TSpan<const FPixel>( Instances ) ), ERHIResourceUsage::VertexBuffer ) ),
              IndexBuffer( Render.MakeBuffer( AsBytes( TSpan<const UInt16>( Indices ) ), ERHIResourceUsage::IndexBuffer ) ),
              Pipeline( MakePipeline( static_cast<UInt32>( sizeof( FPixel ) ) ) )
        {
            /* */
        }

        /** @return The pipeline of the points, whose vertices are InStride bytes apart. */
        [[nodiscard]] TSharedRef<IRHIPipeline> MakePipeline ( const UInt32 InStride ) const
        {
            FRHIGraphicsPipelineDesc Desc;
            Desc.VertexShader         = Render.MakeShader( ERHIShaderStage::Vertex, VertexSource );
            Desc.PixelShader          = Render.MakeShader( ERHIShaderStage::Pixel, PixelSource );
            Desc.Layout               = Require( Render.GetDevice().CreatePipelineLayout( {} ) );
            Desc.ColorFormats         = { ERHIFormat::RGBA8Unorm };
            Desc.Topology             = ERHIPrimitiveTopology::PointList;
            Desc.VertexLayout.Buffers = {
                { .Slot = 0U, .Stride = InStride, .Rate = ERHIVertexInputRate::Vertex },
                { .Slot = 1U, .Stride = static_cast<UInt32>( sizeof( FPixel ) ), .Rate = ERHIVertexInputRate::Instance } };
            Desc.VertexLayout.Attributes = {
                { .Location = 0U, .BufferSlot = 0U, .Format = ERHIFormat::RG32Float, .Offset = 0U },
                { .Location = 1U, .BufferSlot = 1U, .Format = ERHIFormat::RG32Float, .Offset = 0U } };
            return Require( Render.GetDevice().CreateGraphicsPipeline( Desc ) );
        }

        /** @brief Runs InDraw over a black target and checks that it lit InExpected, in ascending order, and nothing else. */
        void Check ( const FStringView InCase,
                     const TVector<UInt32> &InExpected,
                     const TFunction<FRHIExpected( IRHICommandList & )> &InDraw ) const
        {
            constexpr FRHIColorClearValue Black{};
            Render.Submit( [&] ( IRHICommandList &InList )
            {
                LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Render.MakeRendering( { &Color, 1U }, &Black ) ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Pipeline ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetVertexBuffer( 0U, VertexBuffer, 0ULL ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetVertexBuffer( 1U, InstanceBuffer, 0ULL ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetIndexBuffer( IndexBuffer, 0ULL, ERHIIndexFormat::Index16 ) );
                LUMEN_CHECK_HAS_VALUE( InDraw( InList ) );
                LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
            } );

            const TVector<Byte> Texels = Render.Read( Color );
            TVector<UInt32> Lit;
            for ( UInt32 Pixel = 0U; Pixel < TargetSize * TargetSize; ++Pixel )
            {
                if ( Texels[Pixel * 4U] != Byte{ 0U } )
                {
                    Lit.push_back( Pixel );
                }
            }
            LUMEN_CHECK_MSG( Algo::Equal( Lit, InExpected ), std::format( "{}: lit {}, not {}.", InCase, Lit, InExpected ) );
        }

    public:

        FOpenGLRenderFixture Render;
        FRenderTarget Color;
        TSharedRef<IRHIBuffer> VertexBuffer;
        TSharedRef<IRHIBuffer> InstanceBuffer;
        TSharedRef<IRHIBuffer> IndexBuffer;
        TSharedRef<IRHIPipeline> Pipeline;
    };

    /* */

    LUMEN_TEST( OpenGLDrawCommands, DirectDrawsHonourEveryArgument )
    {
        const FDrawFixture Fixture;
        Fixture.Check( "one instance", { PixelAt( 0U, 0U ), PixelAt( 1U, 0U ) }, [] ( IRHICommandList &InList )
        {
            return InList.Draw( { .VertexCount = 2U } );
        } );
        Fixture.Check( "two instances from the second",
                       { PixelAt( 1U, 1U ), PixelAt( 2U, 1U ), PixelAt( 1U, 2U ), PixelAt( 2U, 2U ) },
                       [] ( IRHICommandList &InList )
        {
            return InList.Draw( { .VertexCount = 2U, .InstanceCount = 2U, .FirstVertex = 1U, .FirstInstance = 1U } );
        } );
        Fixture.Check( "indexed with a base vertex",
                       { PixelAt( 2U, 1U ), PixelAt( 3U, 1U ), PixelAt( 2U, 2U ), PixelAt( 3U, 2U ) },
                       [] ( IRHICommandList &InList )
        {
            return InList.DrawIndexed(
                { .IndexCount = 2U, .InstanceCount = 2U, .FirstIndex = 1U, .VertexOffset = 1, .FirstInstance = 1U } );
        } );
    }

    /* */

    LUMEN_TEST( OpenGLDrawCommands, IndirectDrawReadsEveryRecordOfItsBuffer )
    {
        /**
         * NOTE: The first record is skipped by the offset, and the padding by the stride. A backend that ignores the stride
         *       reads the padding as a count: it is zero, because a large one would hang the GPU instead of failing.
         */
        struct FRecord final
        {
            FRHIDrawArguments Arguments;
            UInt32 Padding = 0U;
        };
        const FRecord Records[] = {
            { .Arguments = { .VertexCount = 4U, .InstanceCount = 3U } },
            { .Arguments = { .VertexCount = 2U, .InstanceCount = 1U } },
            { .Arguments = { .VertexCount = 1U, .InstanceCount = 1U, .FirstVertex = 3U, .FirstInstance = 2U } },
        };

        const FDrawFixture Fixture;
        const TSharedRef<IRHIBuffer> Arguments =
            Fixture.Render.MakeBuffer( AsBytes( TSpan<const FRecord>( Records ) ), ERHIResourceUsage::IndirectArgument );
        Fixture.Check( "two records", { PixelAt( 0U, 0U ), PixelAt( 1U, 0U ), PixelAt( 3U, 2U ) },
                       [&Arguments] ( IRHICommandList &InList )
        {
            return InList.DrawIndirect( Arguments, { .Offset = sizeof( FRecord ), .Count = 2U, .Stride = sizeof( FRecord ) } );
        } );
    }

    /* */

    LUMEN_TEST( OpenGLDrawCommands, IndirectDrawNeedsARendering )
    {
        const FDrawFixture Fixture;
        const FRHIDrawArguments Record{ .VertexCount = 1U };
        const TSharedRef<IRHIBuffer> Arguments = Fixture.Render.MakeBuffer(
            AsBytes( TSpan<const FRHIDrawArguments>( &Record, 1U ) ), ERHIResourceUsage::IndirectArgument );
        Fixture.Render.Submit( [&] ( IRHICommandList &InList )
        {
            LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Fixture.Pipeline ) );
            const FRHIExpected Drawn = InList.DrawIndirect( Arguments, { .Stride = sizeof( FRHIDrawArguments ) } );
            LUMEN_CHECK_HAS_ERROR( Drawn );
            LUMEN_CHECK( Drawn.Error().Code == ERHIErrorCode::InvalidState );
        } );
    }

    /* */

    LUMEN_TEST( OpenGLDrawCommands, CreatingAPipelineKeepsTheVertexLayoutOfTheNextDraw )
    {
        const FDrawFixture Fixture;
        const TVector<UInt32> Expected = { PixelAt( 0U, 0U ), PixelAt( 1U, 0U ), PixelAt( 2U, 0U ), PixelAt( 3U, 0U ) };
        const auto DrawAll             = [] ( IRHICommandList &InList )
        {
            return InList.Draw( { .VertexCount = 4U } );
        };
        Fixture.Check( "before", Expected, DrawAll );
        const TSharedRef<IRHIPipeline> Other = Fixture.MakePipeline( static_cast<UInt32>( 2U * sizeof( FPixel ) ) );
        Fixture.Check( "after", Expected, DrawAll );
    }

    /* */

    LUMEN_TEST( OpenGLDrawCommands, IndirectDispatchReadsEveryRecordOfItsBuffer )
    {
        struct FRecord final
        {
            FRHIDispatchArguments Arguments;
            UInt32 Padding = 0U;
        };
        const FRecord Records[] = {
            { .Arguments = { 100U, 1U, 1U } }, { .Arguments = { 2U, 1U, 1U } }, { .Arguments = { 3U, 1U, 1U } } };
        constexpr UInt32 Zero = 0U;

        const FOpenGLRenderFixture Render( TargetSize );
        IRHIDevice &Device = Render.GetDevice();
        const TSharedRef<IRHIBuffer> Arguments =
            Render.MakeBuffer( AsBytes( TSpan<const FRecord>( Records ) ), ERHIResourceUsage::IndirectArgument );
        const TSharedRef<IRHIBuffer> Counter = Render.MakeBuffer(
            AsBytes( TSpan<const UInt32>( &Zero, 1U ) ), ERHIResourceUsage::UnorderedAccess | ERHIResourceUsage::CopySource );

        FRHIBindingLayoutDesc BindingDesc;
        BindingDesc.Entries = { { .Slot = 0U, .Type = ERHIBindingType::ReadWriteBuffer, .Stages = ERHIShaderStage::Compute } };
        const TSharedRef<IRHIBindingLayout> BindingLayout = Require( Device.CreateBindingLayout( BindingDesc ) );
        const TSharedRef<IRHIBindingSet> Set              = Require( Device.CreateBindingSet( BindingLayout ) );
        const FRHIBindingWrite Writes[]                   = {
            { .Slot = 0U, .Resource = FRHIBufferBinding{ .Buffer = Counter, .Offset = 0ULL, .Size = sizeof( UInt32 ) } } };
        LUMEN_CHECK_HAS_VALUE( Set->Write( Writes ) );
        const TSharedRef<IRHIPipelineLayout> Layout =
            Require( Device.CreatePipelineLayout( { .BindingLayouts = { BindingLayout }, .InlineConstants = {} } ) );
        const TSharedRef<IRHIPipeline> Pipeline = Require( Device.CreateComputePipeline(
            { .Shader = Render.MakeShader( ERHIShaderStage::Compute, CountSource ), .Layout = Layout } ) );

        Render.Submit( [&] ( IRHICommandList &InList )
        {
            LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Pipeline ) );
            LUMEN_CHECK_HAS_VALUE( InList.SetBindingSet( 0U, Set ) );
            LUMEN_CHECK_HAS_VALUE(
                InList.DispatchIndirect( Arguments, { .Offset = sizeof( FRecord ), .Count = 2U, .Stride = sizeof( FRecord ) } ) );
            const FRHITransition ToCopy[] = { FRHIBufferTransition{
                .Buffer = Counter, .Before = ERHIResourceState::UnorderedAccess, .After = ERHIResourceState::CopySource } };
            LUMEN_CHECK_HAS_VALUE( InList.Transition( ToCopy ) );
        } );

        const TVector<Byte> Bytes = Render.Read( Counter, sizeof( UInt32 ) );
        UInt32 Invocations        = 0U;
        std::memcpy( &Invocations, Bytes.data(), sizeof( Invocations ) );
        LUMEN_CHECK_EQ( Invocations, 5U );
    }

} // namespace

} // namespace Lumen
