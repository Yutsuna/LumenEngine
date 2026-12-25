/**
 * @file InstancedPassesFeature.hpp
 * @brief Post feature that draws instanced rectangles through a list of passes sharing one depth texture.
 */

#pragma once

#include <Integration/Frame/ForwardTestShaders.hpp>
#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderFrameBuilder.hpp>

#include <Memory/SharedPtr.hpp>
#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>

#include <cstddef>

namespace Lumen
{

/**
 * @class FInstancedPassesFeature
 * @brief Each pass has its own pipeline state and draws its rectangles in one instanced draw, over the same target.
 */
class FInstancedPassesFeature final : public IRenderFeature
{
public:

    /**
     * @struct FRectangle
     * @brief One instance, in normalized device coordinates. The defaults cover the whole target.
     */
    struct FRectangle final
    {
        Float32 Center[2]   = { 0.0F, 0.0F };
        Float32 HalfSize[2] = { 1.0F, 1.0F };
        Float32 Depth       = 0.5F; /**< Device depth, 1 being the nearest. */
        Float32 Color[4]    = { 1.0F, 1.0F, 1.0F, 1.0F };
    };

    /**
     * @struct FPass
     * @brief Rectangles in drawing order and the pipeline state they are drawn with.
     */
    struct FPass final
    {
        TVector<FRectangle> Rectangles;
        FRenderRasterizerState Rasterizer{};
        FRenderDepthState Depth{};
        FRenderBlendState Blend{};

        /** @brief Multiplies the color by a comparison of each rectangle's depth with the depth texture. */
        Bool bSamplesDepth = false;
    };

    explicit FInstancedPassesFeature ( TVector<FPass> InPasses ) noexcept : Passes( std::move( InPasses ) )
    {
        /* */
    }

    FRenderExtensionExpected Initialize ( IRenderFeatureHost &InHost, const FRenderExtent3D &InExtent ) noexcept override
    {
        constexpr FStringView Vertex       = R"(#version 460 core
layout( location = 0 ) in vec2 InCorner;
layout( location = 1 ) in vec2 InCenter;
layout( location = 2 ) in vec2 InHalfSize;
layout( location = 3 ) in float InDepth;
layout( location = 4 ) in vec4 InColor;
layout( location = 0 ) out vec4 Color;
layout( location = 1 ) out vec3 Position;
void main ()
{
    gl_Position = vec4( InCenter + InCorner * InHalfSize, InDepth, 1.0 );
    Color       = InColor;
    Position    = vec3( gl_Position.xy * 0.5 + 0.5, InDepth );
}
)";
        constexpr FStringView Pixel        = R"(#version 460 core
layout( location = 0 ) in vec4 Color;
layout( location = 0 ) out vec4 OutColor;
void main ()
{
    OutColor = Color;
}
)";
        constexpr FStringView ComparePixel = R"(#version 460 core
layout( binding = 0 ) uniform sampler2DShadow Depth;
layout( location = 0 ) in vec4 Color;
layout( location = 1 ) in vec3 Position;
layout( location = 0 ) out vec4 OutColor;
void main ()
{
    OutColor = Color * texture( Depth, Position );
}
)";
        LUMEN_EXPECT( VertexShader, MakeShader( InHost, ERenderShaderStage::Vertex, Vertex ) );
        LUMEN_EXPECT( PixelShader, MakeShader( InHost, ERenderShaderStage::Pixel, Pixel ) );
        LUMEN_EXPECT( ComparePixelShader, MakeShader( InHost, ERenderShaderStage::Pixel, ComparePixel ) );
        LUMEN_EXPECT( PlainLayout, InHost.CreatePipelineLayout( {} ) );

        LUMEN_EXPECT_INTO( DepthTexture, InHost.CreateTexture( { .Extent = InExtent, .Format = SceneDepthState.Format } ) );
        LUMEN_EXPECT_INTO( DepthView, InHost.CreateTextureView( DepthTexture ) );
        LUMEN_EXPECT( Sampler, InHost.CreateSampler(
                                   { .MinFilter = ERenderFilter::Nearest,
                                     .MagFilter = ERenderFilter::Nearest,
                                     .MipFilter = ERenderFilter::Nearest,
                                     .Compare   = TOptional<ERenderCompareFunction>( ERenderCompareFunction::GreaterEqual ) } ) );
        LUMEN_EXPECT( SetLayout, InHost.CreateBindingLayout( { .Entries = { {} } } ) );
        LUMEN_EXPECT( SampledLayout, InHost.CreatePipelineLayout( { .BindingLayouts = { SetLayout }, .InlineConstants = {} } ) );
        LUMEN_EXPECT_INTO( DepthSet, InHost.CreateBindingSet( SetLayout ) );
        const FRenderBindingWrite Write{ .Slot = 0U, .View = DepthView, .Sampler = Sampler };
        LUMEN_TRY( InHost.WriteBindingSet( DepthSet, { &Write, 1ULL } ) );

        TVector<FRectangle> Instances;
        for ( const FPass &Pass : Passes )
        {
            /** NOTE: The depth shares its attribute with the first color channel, which the shader drops. */
            FRenderGraphicsPipelineDesc Desc;
            Desc.VertexShader     = VertexShader;
            Desc.PixelShader      = Pass.bSamplesDepth ? ComparePixelShader : PixelShader;
            Desc.Layout           = Pass.bSamplesDepth ? SampledLayout : PlainLayout;
            Desc.Topology         = ERenderPrimitiveTopology::TriangleStrip;
            Desc.ColorFormats     = { ERenderFormat::RGBA8Unorm };
            Desc.VertexAttributes = { { .Location = 0U, .Format = ERenderFormat::RG32Float },
                                      InstanceAttribute( 1U, ERenderFormat::RG32Float, offsetof( FRectangle, Center ) ),
                                      InstanceAttribute( 2U, ERenderFormat::RG32Float, offsetof( FRectangle, HalfSize ) ),
                                      InstanceAttribute( 3U, ERenderFormat::RG32Float, offsetof( FRectangle, Depth ) ),
                                      InstanceAttribute( 4U, ERenderFormat::RGBA32Float, offsetof( FRectangle, Color ) ) };
            Desc.VertexStride     = sizeof( Float32 ) * 2ULL;
            Desc.InstanceStride   = sizeof( FRectangle );
            Desc.Rasterizer       = Pass.Rasterizer;
            Desc.Depth            = Pass.Depth;
            Desc.Blend            = Pass.Blend;
            LUMEN_EXPECT( Pipeline, InHost.CreateGraphicsPipeline( Desc ) );
            Pipelines.push_back( Pipeline );
            Instances.insert( Instances.end(), Pass.Rectangles.begin(), Pass.Rectangles.end() );
        }

        /**
         * INFO: The strip goes bottom left, bottom right, top left, top right: counter-clockwise on the screen.
         */

        constexpr TArray<Float32, 8U> Corners{ -1.0F, -1.0F, 1.0F, -1.0F, -1.0F, 1.0F, 1.0F, 1.0F };
        LUMEN_EXPECT_INTO( CornerBuffer, MakeVertexBuffer( InHost, Corners.data(), sizeof( Corners ) ) );
        LUMEN_EXPECT_INTO( InstanceBuffer,
                           MakeVertexBuffer( InHost, Instances.data(), Instances.size() * sizeof( FRectangle ) ) );
        return {};
    }

    FRenderExtensionExpected Record ( const FRenderFrameExtensionContext &InContext ) noexcept override
    {
        TUniquePtr<IRenderFrameBuilder> Builder = InContext.Host.CreateFrameBuilder( { .PassCount              = Passes.size(),
                                                                                       .ResourceCount          = 2U,
                                                                                       .ReadCountPerPass       = 1U,
                                                                                       .WriteCountPerPass      = 2U,
                                                                                       .DependencyCountPerPass = 8U,
                                                                                       .TransitionCount        = 16U } );
        LUMEN_TRY( Builder->SetTarget( InContext.TargetTexture ) );
        LUMEN_EXPECT( Target, Builder->Import( InContext.TargetTexture ) );
        LUMEN_EXPECT( Depth, Builder->Import( DepthTexture ) );

        TVector<FRenderFramePassHandle> Handles;
        for ( const FPass &Pass : Passes )
        {
            LUMEN_EXPECT( Handle, Builder->AddPass( true ) );
            LUMEN_TRY( Builder->Write( Handle, Target ) );
            if ( Pass.bSamplesDepth )
            {
                LUMEN_TRY( Builder->Read( Handle, Depth ) );
            }
            else if ( Pass.Depth.bWrite )
            {
                LUMEN_TRY( Builder->Write( Handle, Depth, ERenderResourceState::DepthWrite ) );
            }
            else if ( Pass.Depth.bTest )
            {
                LUMEN_TRY( Builder->Read( Handle, Depth, ERenderResourceState::DepthRead ) );
            }
            Handles.push_back( Handle );
        }

        const TUniquePtr<IRenderCompiledFrame> Compiled = Builder->Compile();
        if ( not Compiled )
        {
            return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::RecordFailed,
                                                          .Message = "The passes did not compile." } );
        }

        USize FirstInstance = 0ULL;
        for ( USize Index = 0ULL; Index < Passes.size(); ++Index )
        {
            const FPass &Pass          = Passes[Index];
            const FRenderPassBody Body = [&] ( IRenderPassEncoder &InEncoder ) noexcept -> FRenderExtensionExpected
            {
                LUMEN_TRY( InEncoder.SetPipeline( Pipelines[Index] ) );
                if ( Pass.bSamplesDepth )
                {
                    LUMEN_TRY( InEncoder.BindSet( 0U, DepthSet ) );
                }
                LUMEN_TRY( InEncoder.SetVertexBuffer( CornerBuffer, 0ULL ) );
                LUMEN_TRY( InEncoder.SetVertexBuffer( InstanceBuffer, FirstInstance * sizeof( FRectangle ),
                                                      ERenderVertexInputRate::Instance ) );
                return InEncoder.Draw( 4U, static_cast<UInt32>( Pass.Rectangles.size() ) );
            };

            TOptional<FRenderDepthAttachment> Attachment;
            if ( Pass.Depth.bTest )
            {
                Attachment.Emplace( FRenderDepthAttachment{
                    .View = DepthView, .LoadOp = Pass.Depth.bWrite ? ERenderLoadOp::Clear : ERenderLoadOp::Load } );
            }
            LUMEN_TRY( Compiled->RecordPassScope( InContext.Encoder, Handles[Index].Ordinal, InContext.TargetView,
                                                  InContext.Extent, ERenderLoadOp::Load, Body, Attachment ) );
            FirstInstance += Pass.Rectangles.size();
        }
        return {};
    }

private:

    [[nodiscard]] static FRenderVertexAttribute
    InstanceAttribute ( const UInt32 InLocation, const ERenderFormat InFormat, const USize InOffset ) noexcept
    {
        return { .Location = InLocation,
                 .Format   = InFormat,
                 .Offset   = static_cast<UInt32>( InOffset ),
                 .Rate     = ERenderVertexInputRate::Instance };
    }

    [[nodiscard]] static TRenderExtensionExpected<FRenderShaderRef>
    MakeShader ( IRenderFeatureHost &InHost, const ERenderShaderStage InStage, const FStringView InSource ) noexcept
    {
        const TVector<Byte> Bytes = MakeSourceBytes( InSource );
        return InHost.CreateShader( { .Stage = InStage, .Bytecode = { Bytes.data(), Bytes.size() } } );
    }

    [[nodiscard]] static TRenderExtensionExpected<FRenderBufferRef>
    MakeVertexBuffer ( IRenderFeatureHost &InHost, const void *const InData, const USize InSize ) noexcept
    {
        LUMEN_EXPECT( Buffer, InHost.CreateBuffer( { .Size = InSize, .Usage = ERenderBufferUsage::Vertex } ) );
        LUMEN_TRY( InHost.WriteBuffer( Buffer, 0ULL, { static_cast<const Byte *>( InData ), InSize } ) );
        return Buffer;
    }

    TVector<FPass> Passes;
    TVector<FRenderPipelineRef> Pipelines;
    FRenderTextureRef DepthTexture;
    FRenderTextureViewRef DepthView;
    FRenderBindingSetRef DepthSet;
    FRenderBufferRef CornerBuffer;
    FRenderBufferRef InstanceBuffer;
};

} // namespace Lumen
