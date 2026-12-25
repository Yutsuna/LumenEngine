/**
 * @file OpenGLPipelineStateTests.cpp
 * @brief The fixed-function state authored in a graphics pipeline, read back from a real GL device.
 * @details The cases of a test share one device on purpose: each must undo what the previous left in GL.
 */

#include "OpenGLRenderFixture.hpp"

#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Bindings/RHIBindingLayoutDesc.hpp>
#include <RHI/Bindings/RHIBindingWrite.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>

#include <Tests/UnitTest.hpp>

#include <format>

namespace Lumen
{

namespace
{

    using namespace RHI;
    using namespace RHIOpenGL::Tests;

    constexpr UInt32 TargetSize = 16U;
    constexpr UInt32 Center     = TargetSize / 2U;

    /** @brief A full-screen triangle, counter-clockwise, at one depth and of one color. */
    constexpr FStringView VertexSource = R"(#version 460 core
layout( std140, binding = 0 ) uniform DrawConstants { vec4 Color; float Depth; };
void main ()
{
    gl_Position = vec4( vec2( gl_VertexID & 1, gl_VertexID >> 1 ) * 4.0 - 1.0, Depth, 1.0 );
}
)";
    constexpr FStringView PixelSource  = R"(#version 460 core
layout( std140, binding = 0 ) uniform DrawConstants { vec4 Color; float Depth; };
layout( location = 0 ) out vec4 Result;
void main ()
{
    Result = Color;
}
)";

    /** @brief The four corners of a rectangle, on pixel centers, in the order of a strip. */
    constexpr FStringView CornersSource = R"(#version 460 core
const vec2 Corners[4] = vec2[]( vec2( 2.5, 4.5 ), vec2( 12.5, 4.5 ), vec2( 2.5, 12.5 ), vec2( 12.5, 12.5 ) );
void main ()
{
    gl_Position = vec4( Corners[gl_VertexID] / 8.0 - 1.0, 0.0, 1.0 );
}
)";

    /** @brief The mean of the samples of each pixel. */
    constexpr FStringView ResolveSource = R"(#version 460 core
layout( binding = 0 ) uniform sampler2DMS Source;
layout( location = 0 ) out vec4 Result;
void main ()
{
    vec4 Sum = vec4( 0.0 );
    for ( int Index = 0; Index < textureSamples( Source ); ++Index )
    {
        Sum += texelFetch( Source, ivec2( gl_FragCoord.xy ), Index );
    }
    Result = Sum / float( textureSamples( Source ) );
}
)";

    /** @brief The std140 block of the full-screen triangle. */
    struct FDrawConstants final
    {
        TArray<Float32, 4U> Color = {};
        Float32 Depth             = 0.0F;
        Float32 Padding[3]        = {};
    };

    using FColor = TArray<Float32, 4U>;

    constexpr FColor Red   = { 1.0F, 0.0F, 0.0F, 1.0F };
    constexpr FColor Green = { 0.0F, 1.0F, 0.0F, 1.0F };
    constexpr FColor Blue  = { 0.0F, 0.0F, 1.0F, 1.0F };
    constexpr FColor White = { 1.0F, 1.0F, 1.0F, 1.0F };
    constexpr FColor Black = { 0.0F, 0.0F, 0.0F, 1.0F };
    constexpr FRHIColorClearValue ClearToBlack{ .Color = Black };

    constexpr ERHIFormat DepthFormats[]   = { ERHIFormat::D16Unorm, ERHIFormat::D24UnormS8Uint, ERHIFormat::D32Float,
                                              ERHIFormat::D32FloatS8Uint };
    constexpr ERHIFormat StencilFormats[] = { ERHIFormat::D24UnormS8Uint, ERHIFormat::D32FloatS8Uint };

    /** @brief The shaders, the color target and the draws shared by every test. */
    class FStateFixture final
    {
    public:

        FStateFixture ()
            : Render( TargetSize ), Color( Render.MakeTarget( ERHIFormat::RGBA8Unorm ) ),
              VertexShader( Render.MakeShader( ERHIShaderStage::Vertex, VertexSource ) ),
              PixelShader( Render.MakeShader( ERHIShaderStage::Pixel, PixelSource ) ), Layout( MakeLayout( {} ) )
        {
            /* */
        }

        /** @return The layout of the draw constants, with InBindingLayouts beside them. */
        [[nodiscard]] TSharedRef<IRHIPipelineLayout>
        MakeLayout ( const TVector<TSharedRef<IRHIBindingLayout>> &InBindingLayouts ) const
        {
            return Require( Render.GetDevice().CreatePipelineLayout(
                { .BindingLayouts  = InBindingLayouts,
                  .InlineConstants = { { .Offset = 0U,
                                         .Size   = static_cast<UInt32>( sizeof( FDrawConstants ) ),
                                         .Stages = ERHIShaderStage::Vertex | ERHIShaderStage::Pixel } } } ) );
        }

        /** @return A pipeline that draws the full-screen triangle, and tests nothing yet. */
        [[nodiscard]] FRHIGraphicsPipelineDesc MakeDesc ( const ERHIFormat InDepthFormat = ERHIFormat::Unknown ) const
        {
            FRHIGraphicsPipelineDesc Desc;
            Desc.VertexShader       = VertexShader;
            Desc.PixelShader        = PixelShader;
            Desc.Layout             = Layout;
            Desc.ColorFormats       = { ERHIFormat::RGBA8Unorm };
            Desc.DepthStencilFormat = InDepthFormat;
            Desc.Rasterizer.Cull    = ERHICullMode::None;
            return Desc;
        }

        /** @return A pipeline that tests the depth, and writes it when asked to. */
        [[nodiscard]] FRHIGraphicsPipelineDesc
        MakeDepthDesc ( const ERHIFormat InDepthFormat, const ERHICompareFunction InCompare, const Bool InbWrite ) const
        {
            FRHIGraphicsPipelineDesc Desc  = MakeDesc( InDepthFormat );
            Desc.DepthStencil.bDepthTest   = true;
            Desc.DepthStencil.bDepthWrite  = InbWrite;
            Desc.DepthStencil.DepthCompare = InCompare;
            return Desc;
        }

        [[nodiscard]] TSharedRef<IRHIPipeline> Make ( const FRHIGraphicsPipelineDesc &InDesc ) const
        {
            return Require( Render.GetDevice().CreateGraphicsPipeline( InDesc ) );
        }

        /** @return A rendering over the color target, cleared to black, and over InDepth, cleared to InClear. */
        [[nodiscard]] FRHIRenderingDesc MakeRendering ( const FRenderTarget &InDepth,
                                                        const FRHIDepthStencilClearValue InClear = {} ) const
        {
            FRHIRenderingDesc Rendering                 = Render.MakeRendering( { &Color, 1U }, &ClearToBlack );
            Rendering.DepthStencilAttachment.View       = InDepth.View;
            Rendering.DepthStencilAttachment.LoadOp     = ERHIRenderingLoadOp::Clear;
            Rendering.DepthStencilAttachment.ClearValue = InClear;
            return Rendering;
        }

        /** @brief Draws the triangle with the bound pipeline. */
        static void DrawBound ( IRHICommandList &InList, const FColor &InColor, const Float32 InDepth )
        {
            const FDrawConstants Constants{ .Color = InColor, .Depth = InDepth };
            LUMEN_CHECK_HAS_VALUE( InList.SetInlineConstants( ERHIShaderStage::Vertex | ERHIShaderStage::Pixel, 0U,
                                                              AsBytes( TSpan<const FDrawConstants>( &Constants, 1U ) ) ) );
            LUMEN_CHECK_HAS_VALUE( InList.Draw( { .VertexCount = 3U } ) );
        }

        /** @brief Binds InPipeline, then draws the triangle. */
        static void
        Draw ( IRHICommandList &InList, const TSharedRef<IRHIPipeline> &InPipeline, const FColor &InColor, const Float32 InDepth )
        {
            LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( InPipeline ) );
            DrawBound( InList, InColor, InDepth );
        }

        /** @brief Checks one pixel of the color target. */
        void Check ( const UInt32 InX, const UInt32 InY, const FColor &InExpected, const FStringView InCase ) const
        {
            const TVector<Byte> Texels = Render.Read( Color );
            const USize First          = static_cast<USize>( InY * TargetSize + InX ) * 4ULL;
            for ( USize Channel = 0ULL; Channel < InExpected.size(); ++Channel )
            {
                const Int32 Actual   = static_cast<Int32>( Texels[First + Channel] );
                const Int32 Expected = static_cast<Int32>( InExpected[Channel] * 255.0F );
                LUMEN_CHECK_MSG( Actual == Expected, std::format( "{}: channel {} of pixel ({}, {}) is {}, not {}.", InCase,
                                                                  Channel, InX, InY, Actual, Expected ) );
            }
        }

    public:

        FOpenGLRenderFixture Render;
        FRenderTarget Color;
        TSharedRef<IRHIShader> VertexShader;
        TSharedRef<IRHIShader> PixelShader;
        TSharedRef<IRHIPipelineLayout> Layout;
    };

    /** @brief The pass that writes the mean of the samples of a target to the color target of the fixture. */
    class FSampleResolver final
    {
    public:

        explicit FSampleResolver ( const FStateFixture &InFixture )
            : Fixture( InFixture ),
              BindingLayout( Require( InFixture.Render.GetDevice().CreateBindingLayout(
                  { .Entries = { { .Slot = 0U, .Type = ERHIBindingType::Texture, .Stages = ERHIShaderStage::Pixel } } } ) ) ),
              Pipeline( MakePipeline() )
        {
            /* */
        }

        /** @return The set that makes InSource the target to resolve. */
        [[nodiscard]] TSharedRef<IRHIBindingSet> MakeSet ( const FRenderTarget &InSource ) const
        {
            const TSharedRef<IRHIBindingSet> Set = Require( Fixture.Render.GetDevice().CreateBindingSet( BindingLayout ) );
            const FRHIBindingWrite Writes[]      = { { .Slot = 0U, .Resource = FRHITextureBinding{ .View = InSource.View } } };
            LUMEN_CHECK_HAS_VALUE( Set->Write( Writes ) );
            return Set;
        }

        void Record ( IRHICommandList &InList, const TSharedRef<IRHIBindingSet> &InSet ) const
        {
            LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Fixture.Render.MakeRendering( { &Fixture.Color, 1U }, nullptr ) ) );
            LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Pipeline ) );
            LUMEN_CHECK_HAS_VALUE( InList.SetBindingSet( 0U, InSet ) );
            /** NOTE: The vertex shader reads its depth: constants that nobody wrote are not zero, they are undefined. */
            FStateFixture::DrawBound( InList, Black, 0.0F );
            LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
        }

    private:

        [[nodiscard]] TSharedRef<IRHIPipeline> MakePipeline () const
        {
            FRHIGraphicsPipelineDesc Desc = Fixture.MakeDesc();
            Desc.PixelShader              = Fixture.Render.MakeShader( ERHIShaderStage::Pixel, ResolveSource );
            Desc.Layout                   = Fixture.MakeLayout( { BindingLayout } );
            return Fixture.Make( Desc );
        }

    private:

        const FStateFixture &Fixture;
        TSharedRef<IRHIBindingLayout> BindingLayout;
        TSharedRef<IRHIPipeline> Pipeline;
    };

    /* */

    LUMEN_TEST( OpenGLDepthState, NearestSurfaceWinsInEitherOrder )
    {
        struct FDepthCase final
        {
            ERHICompareFunction Compare;
            Float32 Clear;
            Float32 Near;
            Float32 Far;
        };
        constexpr FDepthCase Cases[] = { { ERHICompareFunction::Less, 1.0F, 0.25F, 0.75F },
                                         { ERHICompareFunction::GreaterEqual, 0.0F, 0.75F, 0.25F } };

        const FStateFixture Fixture;
        for ( const ERHIFormat Format : DepthFormats )
        {
            const FRenderTarget Depth = Fixture.Render.MakeTarget( Format );
            for ( const FDepthCase &Case : Cases )
            {
                const TSharedRef<IRHIPipeline> Pipeline = Fixture.Make( Fixture.MakeDepthDesc( Format, Case.Compare, true ) );
                for ( const Bool bNearFirst : { true, false } )
                {
                    Fixture.Render.Submit( [&] ( IRHICommandList &InList )
                    {
                        LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Fixture.MakeRendering( Depth, { .Depth = Case.Clear } ) ) );
                        FStateFixture::Draw( InList, Pipeline, bNearFirst ? Green : Red, bNearFirst ? Case.Near : Case.Far );
                        FStateFixture::Draw( InList, Pipeline, bNearFirst ? Red : Green, bNearFirst ? Case.Far : Case.Near );
                        LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
                    } );
                    Fixture.Check( Center, Center, Green,
                                   std::format( "format {}, compare {}, near first {}", static_cast<UInt32>( Format ),
                                                static_cast<UInt32>( Case.Compare ), bNearFirst ) );
                }
            }
        }
    }

    /* */

    LUMEN_TEST( OpenGLDepthState, LoadClearWritesItsValueThroughAClosedMask )
    {
        const FStateFixture Fixture;
        for ( const ERHIFormat Format : DepthFormats )
        {
            const FRenderTarget Depth = Fixture.Render.MakeTarget( Format );
            const TSharedRef<IRHIPipeline> Writes =
                Fixture.Make( Fixture.MakeDepthDesc( Format, ERHICompareFunction::Less, true ) );
            const TSharedRef<IRHIPipeline> Reads =
                Fixture.Make( Fixture.MakeDepthDesc( Format, ERHICompareFunction::Less, false ) );
            Fixture.Render.Submit( [&] ( IRHICommandList &InList )
            {
                LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Fixture.MakeRendering( Depth ) ) );
                FStateFixture::Draw( InList, Writes, Red, 0.1F );
                LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );

                /**
                 * INFO: The bound pipeline closes the depth mask before the clear. Blue wins only if the clear replaced
                 *       0.1 with 0.5, and if the mask is closed again: green at 0.4 must not hide blue at 0.45.
                 */
                LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Reads ) );
                LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Fixture.MakeRendering( Depth, { .Depth = 0.5F } ) ) );
                FStateFixture::DrawBound( InList, Green, 0.4F );
                FStateFixture::DrawBound( InList, Blue, 0.45F );
                FStateFixture::DrawBound( InList, Red, 0.6F );
                LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
            } );
            Fixture.Check( Center, Center, Blue, std::format( "format {}", static_cast<UInt32>( Format ) ) );
        }
    }

    /* */

    LUMEN_TEST( OpenGLDepthState, ViewportDepthRangeEndsWithItsRendering )
    {
        const FStateFixture Fixture;
        const FRenderTarget Depth = Fixture.Render.MakeTarget( ERHIFormat::D32Float );
        const TSharedRef<IRHIPipeline> Pipeline =
            Fixture.Make( Fixture.MakeDepthDesc( ERHIFormat::D32Float, ERHICompareFunction::Less, true ) );
        Fixture.Render.Submit( [&] ( IRHICommandList &InList )
        {
            FRHIRenderingDesc Rendering = Fixture.MakeRendering( Depth, { .Depth = 0.6F } );
            LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Rendering ) );
            LUMEN_CHECK_HAS_VALUE( InList.SetViewport( { .Width    = static_cast<Float32>( TargetSize ),
                                                         .Height   = static_cast<Float32>( TargetSize ),
                                                         .MinDepth = 0.0F,
                                                         .MaxDepth = 0.5F } ) );
            FStateFixture::Draw( InList, Pipeline, Green, 1.0F );
            LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );

            Rendering.ColorAttachments.front().LoadOp = ERHIRenderingLoadOp::Load;
            LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Rendering ) );
            FStateFixture::Draw( InList, Pipeline, Red, 0.75F );
            LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
        } );
        Fixture.Check( Center, Center, Green, "halved range, then the full one" );
    }

    /* */

    LUMEN_TEST( OpenGLDepthState, DepthBiasIsNotInheritedByTheNextPipeline )
    {
        constexpr Float32 Bias = -16.0F;
        const FStateFixture Fixture;
        for ( const ERHIFormat Format : { ERHIFormat::D24UnormS8Uint, ERHIFormat::D32Float } )
        {
            const FRenderTarget Depth = Fixture.Render.MakeTarget( Format );

            const TSharedRef<IRHIPipeline> Base =
                Fixture.Make( Fixture.MakeDepthDesc( Format, ERHICompareFunction::Less, true ) );
            FRHIGraphicsPipelineDesc Desc          = Fixture.MakeDepthDesc( Format, ERHICompareFunction::Less, false );
            const TSharedRef<IRHIPipeline> Plain   = Fixture.Make( Desc );
            Desc.DynamicStates                     = ERHIDynamicState::DepthBias;
            const TSharedRef<IRHIPipeline> Dynamic = Fixture.Make( Desc );
            Desc.DynamicStates                     = ERHIDynamicState::None;
            Desc.Rasterizer.DepthBiasConstant      = Bias;
            const TSharedRef<IRHIPipeline> Biased  = Fixture.Make( Desc );

            for ( const Bool bDynamic : { false, true } )
            {
                Fixture.Render.Submit( [&] ( IRHICommandList &InList )
                {
                    LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Fixture.MakeRendering( Depth ) ) );
                    FStateFixture::Draw( InList, Base, Red, 0.5F );
                    LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( bDynamic ? Dynamic : Biased ) );
                    if ( bDynamic )
                    {
                        LUMEN_CHECK_HAS_VALUE( InList.SetDepthBias( Bias, 0.0F ) );
                    }
                    FStateFixture::DrawBound( InList, Green, 0.5F );
                    FStateFixture::Draw( InList, Plain, Blue, 0.5F );
                    FStateFixture::Draw( InList, Dynamic, Blue, 0.5F );
                    LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
                } );
                Fixture.Check( Center, Center, Green,
                               std::format( "format {}, dynamic {}", static_cast<UInt32>( Format ), bDynamic ) );
            }
        }
    }

    /* */

    LUMEN_TEST( OpenGLDepthState, DepthClipFollowsThePipeline )
    {
        const FStateFixture Fixture;
        FRHIGraphicsPipelineDesc Desc          = Fixture.MakeDesc();
        const TSharedRef<IRHIPipeline> Clipped = Fixture.Make( Desc );
        Desc.Rasterizer.bDepthClip             = false;
        const TSharedRef<IRHIPipeline> Clamped = Fixture.Make( Desc );
        Fixture.Render.Submit( [&] ( IRHICommandList &InList )
        {
            constexpr Float32 BeyondTheFarPlane = 1.5F;
            LUMEN_CHECK_HAS_VALUE(
                InList.BeginRendering( Fixture.Render.MakeRendering( { &Fixture.Color, 1U }, &ClearToBlack ) ) );
            FStateFixture::Draw( InList, Clamped, Green, BeyondTheFarPlane );
            FStateFixture::Draw( InList, Clipped, Red, BeyondTheFarPlane );
            LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
        } );
        Fixture.Check( Center, Center, Green, "clamped, then clipped" );
    }

    /* */

    LUMEN_TEST( OpenGLStencilState, ReferenceIsWrittenComparedAndNotInherited )
    {
        constexpr UInt32 Reference = 7U;
        const FStateFixture Fixture;
        for ( const ERHIFormat Format : StencilFormats )
        {
            const FRenderTarget Depth = Fixture.Render.MakeTarget( Format );

            FRHIGraphicsPipelineDesc Desc           = Fixture.MakeDesc( Format );
            const TSharedRef<IRHIPipeline> Ignores  = Fixture.Make( Desc );
            Desc.DepthStencil.bStencilTest          = true;
            Desc.DepthStencil.Front.Compare         = ERHICompareFunction::Equal;
            const TSharedRef<IRHIPipeline> IsZero   = Fixture.Make( Desc );
            Desc.DynamicStates                      = ERHIDynamicState::StencilReference;
            const TSharedRef<IRHIPipeline> IsMarked = Fixture.Make( Desc );
            Desc.DepthStencil.Front                 = { .PassOp = ERHIStencilOp::Replace };
            const TSharedRef<IRHIPipeline> Marks    = Fixture.Make( Desc );

            FRHIRenderingDesc Rendering = Fixture.MakeRendering( Depth );
            Fixture.Render.Submit( [&] ( IRHICommandList &InList )
            {
                LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Rendering ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetScissor( { 0, 0, Center, TargetSize } ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Marks ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetStencilReference( Reference ) );
                FStateFixture::DrawBound( InList, Red, 0.0F );
                LUMEN_CHECK_HAS_VALUE( InList.SetScissor( { 0, 0, TargetSize, TargetSize } ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( IsMarked ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetStencilReference( Reference ) );
                FStateFixture::DrawBound( InList, Green, 0.0F );
                FStateFixture::Draw( InList, IsZero, Blue, 0.0F );
                LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
            } );
            Fixture.Check( 0U, Center, Green, "marked half" );
            Fixture.Check( TargetSize - 1U, Center, Blue, "other half" );

            Rendering.DepthStencilAttachment.LoadOp = ERHIRenderingLoadOp::Load;
            Fixture.Render.Submit( [&] ( IRHICommandList &InList )
            {
                LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Rendering ) );
                FStateFixture::Draw( InList, Ignores, White, 0.0F );
                LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
            } );
            Fixture.Check( 0U, Center, White, "marked half, without a test" );
            Fixture.Check( TargetSize - 1U, Center, White, "other half, without a test" );
        }
    }

    /* */

    LUMEN_TEST( OpenGLStencilState, EachFaceHasItsOwnOperation )
    {
        constexpr UInt32 Written  = 7U;
        constexpr UInt32 Inverted = 0xFFU;
        const FStateFixture Fixture;
        const FRenderTarget Depth = Fixture.Render.MakeTarget( ERHIFormat::D24UnormS8Uint );

        FRHIGraphicsPipelineDesc Desc         = Fixture.MakeDesc( ERHIFormat::D24UnormS8Uint );
        Desc.DynamicStates                    = ERHIDynamicState::StencilReference;
        Desc.DepthStencil.bStencilTest        = true;
        Desc.DepthStencil.Front.Compare       = ERHICompareFunction::Equal;
        const TSharedRef<IRHIPipeline> Equals = Fixture.Make( Desc );
        Desc.DepthStencil.Front               = { .PassOp = ERHIStencilOp::Replace };
        Desc.DepthStencil.Back                = { .PassOp = ERHIStencilOp::Invert };

        for ( const ERHIFrontFace FrontFace : { ERHIFrontFace::CounterClockwise, ERHIFrontFace::Clockwise } )
        {
            const Bool bFront                    = FrontFace == ERHIFrontFace::CounterClockwise;
            Desc.Rasterizer.FrontFace            = FrontFace;
            const TSharedRef<IRHIPipeline> Marks = Fixture.Make( Desc );
            Fixture.Render.Submit( [&] ( IRHICommandList &InList )
            {
                LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Fixture.MakeRendering( Depth ) ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Marks ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetStencilReference( Written ) );
                FStateFixture::DrawBound( InList, Red, 0.0F );
                LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Equals ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetStencilReference( bFront ? Written : Inverted ) );
                FStateFixture::DrawBound( InList, Green, 0.0F );
                LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
            } );
            Fixture.Check( Center, Center, Green, bFront ? "front face" : "back face" );
        }
    }

    /* */

    LUMEN_TEST( OpenGLRasterizerState, TopologyAndFillFollowThePipeline )
    {
        /** NOTE: An edge shared with the background belongs to either side: such a pixel is not checked. */
        enum class EExpected : UInt8
        {
            Empty,
            Drawn,
            Either,
        };
        using enum EExpected;

        struct FProbe final
        {
            UInt32 X;
            UInt32 Y;
        };
        constexpr USize ProbeCount          = 5ULL;
        constexpr FProbe Probes[ProbeCount] = {
            { 2U, 4U },   /**< The first corner. */
            { 7U, 4U },   /**< The middle of the first side. */
            { 7U, 8U },   /**< The middle of the diagonal. */
            { 4U, 6U },   /**< Inside the first triangle. */
            { 10U, 10U }, /**< Inside the second triangle. */
        };

        struct FShapeCase final
        {
            FStringView Name;
            ERHIPrimitiveTopology Topology;
            ERHIFillMode Fill;
            UInt32 VertexCount;
            EExpected Expected[ProbeCount];
        };
        constexpr FShapeCase Cases[] = {
            { "points", ERHIPrimitiveTopology::PointList, ERHIFillMode::Solid, 4U, { Drawn, Empty, Empty, Empty, Empty } },
            { "lines", ERHIPrimitiveTopology::LineList, ERHIFillMode::Solid, 4U, { Drawn, Drawn, Empty, Empty, Empty } },
            { "line strip", ERHIPrimitiveTopology::LineStrip, ERHIFillMode::Solid, 4U, { Drawn, Drawn, Drawn, Empty, Empty } },
            { "outline",
              ERHIPrimitiveTopology::TriangleList,
              ERHIFillMode::Wireframe,
              3U,
              { Either, Drawn, Drawn, Empty, Empty } },
            { "corners", ERHIPrimitiveTopology::TriangleList, ERHIFillMode::Point, 3U, { Drawn, Empty, Empty, Empty, Empty } },
            { "triangle",
              ERHIPrimitiveTopology::TriangleList,
              ERHIFillMode::Solid,
              3U,
              { Either, Either, Either, Drawn, Empty } },
            { "strip", ERHIPrimitiveTopology::TriangleStrip, ERHIFillMode::Solid, 4U, { Either, Either, Drawn, Drawn, Drawn } },
        };

        const FStateFixture Fixture;
        FRHIGraphicsPipelineDesc Desc = Fixture.MakeDesc();
        Desc.VertexShader             = Fixture.Render.MakeShader( ERHIShaderStage::Vertex, CornersSource );
        for ( const FShapeCase &Case : Cases )
        {
            Desc.Topology                           = Case.Topology;
            Desc.Rasterizer.Fill                    = Case.Fill;
            const TSharedRef<IRHIPipeline> Pipeline = Fixture.Make( Desc );
            Fixture.Render.Submit( [&] ( IRHICommandList &InList )
            {
                const FDrawConstants Constants{ .Color = White };
                LUMEN_CHECK_HAS_VALUE(
                    InList.BeginRendering( Fixture.Render.MakeRendering( { &Fixture.Color, 1U }, &ClearToBlack ) ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Pipeline ) );
                LUMEN_CHECK_HAS_VALUE( InList.SetInlineConstants( ERHIShaderStage::Pixel, 0U,
                                                                  AsBytes( TSpan<const FDrawConstants>( &Constants, 1U ) ) ) );
                LUMEN_CHECK_HAS_VALUE( InList.Draw( { .VertexCount = Case.VertexCount } ) );
                LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
            } );
            for ( USize Index = 0ULL; Index < ProbeCount; ++Index )
            {
                if ( Case.Expected[Index] != Either )
                {
                    Fixture.Check( Probes[Index].X, Probes[Index].Y, Case.Expected[Index] == Drawn ? White : Black, Case.Name );
                }
            }
        }
    }

    /* */

    LUMEN_TEST( OpenGLMultisampleState, MaskAndAlphaCoverageSelectTheSamples )
    {
        constexpr ERHISampleCount Samples = ERHISampleCount::Count4;
        constexpr UInt32 EverySample      = FRHIMultisampleState{}.SampleMask;

        struct FCoverageCase final
        {
            FStringView Name;
            UInt32 SampleMask;
            Bool bAlphaToCoverage;
            Float32 Alpha;
            Int32 Lowest;
            Int32 Highest;
        };
        constexpr FCoverageCase Cases[] = { { "every sample", EverySample, false, 1.0F, 255, 255 },
                                            { "two samples of four", 0b0101U, false, 1.0F, 127, 128 },
                                            { "half an alpha", EverySample, true, 0.5F, 63, 192 },
                                            { "every sample again", EverySample, false, 0.5F, 255, 255 } };

        const FStateFixture Fixture;
        IRHIDevice &Device = Fixture.Render.GetDevice();
        LUMEN_CHECK( Device.GetLimits().MaxColorSamples >= ToSampleCount( Samples ) );
        LUMEN_CHECK( Device.GetLimits().MaxDepthSamples >= ToSampleCount( Samples ) );
        const FRenderTarget Color = Fixture.Render.MakeTarget( ERHIFormat::RGBA8Unorm, Samples );
        const FRenderTarget Depth = Fixture.Render.MakeTarget( ERHIFormat::D32Float, Samples );

        const FSampleResolver Resolver( Fixture );
        const TSharedRef<IRHIBindingSet> Set = Resolver.MakeSet( Color );

        FRHIGraphicsPipelineDesc Desc       = Fixture.MakeDepthDesc( ERHIFormat::D32Float, ERHICompareFunction::Less, true );
        Desc.Multisample.Count              = Samples;
        const TSharedRef<IRHIPipeline> Rest = Fixture.Make( Desc );
        for ( const FCoverageCase &Case : Cases )
        {
            Desc.Multisample.SampleMask             = Case.SampleMask;
            Desc.Multisample.bAlphaToCoverage       = Case.bAlphaToCoverage;
            const TSharedRef<IRHIPipeline> Pipeline = Fixture.Make( Desc );
            Fixture.Render.Submit( [&] ( IRHICommandList &InList )
            {
                FRHIRenderingDesc Rendering             = Fixture.MakeRendering( Depth );
                Rendering.ColorAttachments.front().View = Color.View;
                LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Rendering ) );
                FStateFixture::Draw( InList, Pipeline, { 1.0F, 1.0F, 1.0F, Case.Alpha }, 0.25F );
                /** NOTE: Farther and black: it may only fill the samples the first draw left out. */
                FStateFixture::Draw( InList, Rest, Black, 0.75F );
                LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );

                Resolver.Record( InList, Set );
            } );
            const TVector<Byte> Texels = Fixture.Render.Read( Fixture.Color );
            const Int32 Mean           = static_cast<Int32>( Texels[( Center * TargetSize + Center ) * 4U] );
            LUMEN_CHECK_MSG( Mean >= Case.Lowest and Mean <= Case.Highest,
                             std::format( "{}: the mean is {}, not in [{}, {}].", Case.Name, Mean, Case.Lowest, Case.Highest ) );
        }
    }

    /* */

    LUMEN_TEST( OpenGLStateCache, ARecycledTextureNameIsBoundAgain )
    {
        /** NOTE: Each target is released before the next one is made, and GL gives it the name of the previous one. */
        const FStateFixture Fixture;
        const FSampleResolver Resolver( Fixture );
        for ( const FColor &Cleared : { Red, Green, Blue } )
        {
            const FRenderTarget Source           = Fixture.Render.MakeTarget( ERHIFormat::RGBA8Unorm, ERHISampleCount::Count4 );
            const TSharedRef<IRHIBindingSet> Set = Resolver.MakeSet( Source );
            const FRHIColorClearValue Clear{ .Color = Cleared };
            Fixture.Render.Submit( [&] ( IRHICommandList &InList )
            {
                LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Fixture.Render.MakeRendering( { &Source, 1U }, &Clear ) ) );
                LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
                Resolver.Record( InList, Set );
            } );
            Fixture.Check( Center, Center, Cleared, "released, then made again" );
        }
    }

    /* */

    LUMEN_TEST( OpenGLPipelineLimits, RefusesWhatTheDeviceCannotDraw )
    {
        const FStateFixture Fixture;
        IRHIDevice &Device            = Fixture.Render.GetDevice();
        FRHIGraphicsPipelineDesc Desc = Fixture.MakeDesc();

        Desc.Topology                                                = ERHIPrimitiveTopology::PatchList;
        const TExpected<TSharedRef<IRHIPipeline>, FRHIError> Patches = Device.CreateGraphicsPipeline( Desc );
        LUMEN_CHECK_HAS_ERROR( Patches );
        LUMEN_CHECK( Patches.Error().Code == ERHIErrorCode::Unsupported );
        Desc.Topology = ERHIPrimitiveTopology::TriangleList;

        const auto CheckRefused = [&Device, &Desc] ( const ERHIFormat InFormat, const UInt32 InSamples )
        {
            const ERHISampleCount Samples = static_cast<ERHISampleCount>( InSamples );
            Desc.Multisample.Count        = Samples;
            LUMEN_CHECK_HAS_ERROR( Device.CreateGraphicsPipeline( Desc ) );

            FRHITextureDesc Texture;
            Texture.Extent      = { TargetSize, TargetSize, 1U };
            Texture.Format      = InFormat;
            Texture.SampleCount = Samples;
            Texture.Usage       = ERHIResourceUsage::ShaderResource;
            LUMEN_CHECK_HAS_ERROR( Device.CreateTexture( Texture ) );
        };
        CheckRefused( ERHIFormat::RGBA8Unorm, Device.GetLimits().MaxColorSamples * 2U );
        Desc.ColorFormats.clear();
        Desc.DepthStencilFormat = ERHIFormat::D32Float;
        CheckRefused( ERHIFormat::D32Float, Device.GetLimits().MaxDepthSamples * 2U );
    }

} // namespace

} // namespace Lumen
