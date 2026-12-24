/**
 * @file PostFeatureProbes.hpp
 * @brief Post features used by the ordering and drawing tests.
 */

#pragma once

#include <Integration/Frame/ForwardTestShaders.hpp>
#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderFrameBuilder.hpp>

#include <Memory/SharedPtr.hpp>
#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @class FOrderProbePostFeature
 * @brief Appends its identifier to a shared log every time it records.
 */
class FOrderProbePostFeature final : public IRenderFeature
{
public:

    FOrderProbePostFeature ( const Int32 InId, TVector<Int32> &InLog ) noexcept : Id( InId ), Log( InLog )
    {
        /* */
    }

    FRenderExtensionExpected Initialize ( IRenderFeatureHost LUMEN_UNUSED &InHost,
                                          const FRenderExtent3D &InExtent ) noexcept override
    {
        ++InitializeCount;
        LastExtent = InExtent;
        if ( bFailInitialize )
        {
            return MakeUnexpected(
                FRenderExtensionError{ ERenderExtensionErrorCode::InvalidDesc, "Probe initialization refused." } );
        }
        return {};
    }

    FRenderExtensionExpected Resize ( const FRenderExtent3D &InExtent ) noexcept override
    {
        ++ResizeCount;
        LastExtent = InExtent;
        return {};
    }

    FRenderExtensionExpected Record ( const FRenderFrameExtensionContext LUMEN_UNUSED &InContext ) noexcept override
    {
        Log.push_back( Id );
        if ( bFailRecord )
        {
            return MakeUnexpected( FRenderExtensionError{ ERenderExtensionErrorCode::RecordFailed, "Probe record refused." } );
        }
        return {};
    }

    void Commit ( UInt64 LUMEN_UNUSED InTimelineValue, FRenderFrameStatus LUMEN_UNUSED &InOutStatus ) noexcept override
    {
        CommitCount.fetch_add( 1ULL, std::memory_order_release );
    }

    Bool bFailInitialize   = false;
    Bool bFailRecord       = false;
    UInt64 InitializeCount = 0ULL;
    UInt64 ResizeCount     = 0ULL;
    TAtomic<UInt64> CommitCount{ 0ULL };
    FRenderExtent3D LastExtent{};

private:

    Int32 Id = 0;
    TVector<Int32> &Log;
};

/**
 * @class FQuadPostFeature
 * @brief Draws one indexed quad twice with premultiplied alpha through every extended extension entry point.
 * @details The quad covers the whole target; the scissor keeps only the left half, so the result proves the
 *          vertex buffer, index buffer, blend preset, scissor and indexed draw end to end.
 */
class FQuadPostFeature final : public IRenderFeature
{
public:

    /** @param InFormat Source on a real device, Null on the Null backend (one placeholder byte per stage). */
    explicit FQuadPostFeature ( const ERenderShaderFormat InFormat ) noexcept : ShaderFormat( InFormat )
    {
        /* */
    }

    FRenderExtensionExpected Initialize ( IRenderFeatureHost &InHost,
                                          const FRenderExtent3D LUMEN_UNUSED &InExtent ) noexcept override
    {
        constexpr FStringView Vertex    = R"(#version 460 core
layout( location = 0 ) in vec2 InPosition;
layout( location = 1 ) in vec4 InColor;
layout( location = 0 ) out vec4 Color;
void main ()
{
    gl_Position = vec4( InPosition, 0.0, 1.0 );
    Color = InColor;
}
)";
        constexpr FStringView Pixel     = R"(#version 460 core
layout( location = 0 ) in vec4 Color;
layout( location = 0 ) out vec4 OutColor;
void main ()
{
    OutColor = Color;
}
)";
        const Bool bSource              = ShaderFormat == ERenderShaderFormat::Source;
        const TVector<Byte> VertexBytes = bSource ? MakeSourceBytes( Vertex ) : TVector<Byte>{ Byte{ 1U } };
        const TVector<Byte> PixelBytes  = bSource ? MakeSourceBytes( Pixel ) : TVector<Byte>{ Byte{ 1U } };
        LUMEN_EXPECT( VertexShader, InHost.CreateShader( { .Stage    = ERenderShaderStage::Vertex,
                                                           .Format   = ShaderFormat,
                                                           .Bytecode = { VertexBytes.data(), VertexBytes.size() } } ) );
        LUMEN_EXPECT( PixelShader, InHost.CreateShader( { .Stage    = ERenderShaderStage::Pixel,
                                                          .Format   = ShaderFormat,
                                                          .Bytecode = { PixelBytes.data(), PixelBytes.size() } } ) );
        LUMEN_EXPECT( PipelineLayout, InHost.CreatePipelineLayout( {} ) );

        FRenderGraphicsPipelineDesc PipelineDesc;
        PipelineDesc.VertexShader     = VertexShader;
        PipelineDesc.PixelShader      = PixelShader;
        PipelineDesc.Layout           = PipelineLayout;
        PipelineDesc.ColorFormats     = { ERenderFormat::RGBA8Unorm };
        PipelineDesc.VertexAttributes = { { .Location = 0U, .Format = ERenderFormat::RG32Float, .Offset = 0U },
                                          { .Location = 1U, .Format = ERenderFormat::RGBA32Float, .Offset = 8U } };
        PipelineDesc.VertexStride     = sizeof( FVertex );
        PipelineDesc.Blend            = FRenderBlendState::PremultipliedAlpha();
        PipelineDesc.bDynamicScissor  = true;
        LUMEN_EXPECT_INTO( Pipeline, InHost.CreateGraphicsPipeline( PipelineDesc ) );

        /**
         * INFO: Premultiplied half-covered red: 0.5 coverage of pure red is (0.5, 0, 0, 0.5).
         */

        constexpr TArray<FVertex, 4U> Vertices{ {
            { { -1.0F, -1.0F }, { 0.5F, 0.0F, 0.0F, 0.5F } },
            { { 1.0F, -1.0F }, { 0.5F, 0.0F, 0.0F, 0.5F } },
            { { -1.0F, 1.0F }, { 0.5F, 0.0F, 0.0F, 0.5F } },
            { { 1.0F, 1.0F }, { 0.5F, 0.0F, 0.0F, 0.5F } },
        } };
        constexpr TArray<UInt32, 6U> Indices{ { 0U, 1U, 2U, 2U, 1U, 3U } };
        LUMEN_EXPECT_INTO( VertexBuffer,
                           InHost.CreateBuffer( { .Size = sizeof( Vertices ), .Usage = ERenderBufferUsage::Vertex } ) );
        LUMEN_EXPECT_INTO( IndexBuffer,
                           InHost.CreateBuffer( { .Size = sizeof( Indices ), .Usage = ERenderBufferUsage::Index } ) );
        LUMEN_TRY(
            InHost.WriteBuffer( VertexBuffer, 0ULL, { reinterpret_cast<const Byte *>( Vertices.data() ), sizeof( Vertices ) } ) );
        LUMEN_TRY(
            InHost.WriteBuffer( IndexBuffer, 0ULL, { reinterpret_cast<const Byte *>( Indices.data() ), sizeof( Indices ) } ) );

        /**
         * INFO: A 2x2 RGBA8 texture exercises the blocking texel upload; the pipeline above does not sample it.
         */

        LUMEN_EXPECT_INTO( Atlas, InHost.CreateTexture( { .Extent = { 2U, 2U, 1U }, .Format = ERenderFormat::RGBA8Unorm } ) );
        const TArray<Byte, 16U> Texels{};
        LUMEN_TRY( InHost.WriteTexture( Atlas, { Texels.data(), Texels.size() } ) );
        ++InitializeCount;
        return {};
    }

    FRenderExtensionExpected Record ( const FRenderFrameExtensionContext &InContext ) noexcept override
    {
        TUniquePtr<IRenderFrameBuilder> Builder = InContext.Host.CreateFrameBuilder(
            { .PassCount = 1U, .ResourceCount = 1U, .WriteCountPerPass = 1U, .TransitionCount = 4U } );
        LUMEN_EXPECT( Imported, Builder->Import( InContext.TargetTexture ) );
        LUMEN_TRY( Builder->SetTarget( InContext.TargetTexture ) );
        LUMEN_EXPECT( Pass, Builder->AddPass( true ) );
        LUMEN_TRY( Builder->Write( Pass, Imported ) );
        const TUniquePtr<IRenderCompiledFrame> Compiled = Builder->Compile();
        if ( not Compiled )
        {
            return MakeUnexpected(
                FRenderExtensionError{ ERenderExtensionErrorCode::RecordFailed, "Quad frame did not compile." } );
        }

        const FRenderExtent3D Extent = InContext.Extent;
        const FRenderPassBody Body   = [&] ( IRenderPassEncoder &InEncoder ) noexcept -> FRenderExtensionExpected
        {
            LUMEN_TRY( InEncoder.SetPipeline( Pipeline ) );
            LUMEN_TRY( InEncoder.SetScissor( { .X = 0, .Y = 0, .Width = Extent.Width / 2U, .Height = Extent.Height } ) );
            LUMEN_TRY( InEncoder.SetVertexBuffer( VertexBuffer, 0ULL ) );
            LUMEN_TRY( InEncoder.SetIndexBuffer( IndexBuffer, 0ULL ) );

            /** NOTE: Drawn twice: over a black target, a single quad looks the same with and without blending. */
            LUMEN_TRY( InEncoder.DrawIndexed( 6U, 0U, 0 ) );
            LUMEN_TRY( InEncoder.DrawIndexed( 6U, 0U, 0 ) );
            return {};
        };
        LUMEN_TRY( Compiled->RecordPassScope( InContext.Encoder, Pass.Ordinal, InContext.TargetView, Extent, ERenderLoadOp::Load,
                                              Body ) );
        ++RecordCount;
        return {};
    }

    UInt64 InitializeCount = 0ULL;
    UInt64 RecordCount     = 0ULL;

private:

    struct FVertex final
    {
        Float32 Position[2];
        Float32 Color[4];
    };

    ERenderShaderFormat ShaderFormat = ERenderShaderFormat::Source;
    FRenderPipelineRef Pipeline;
    FRenderBufferRef VertexBuffer;
    FRenderBufferRef IndexBuffer;
    FRenderTextureRef Atlas;
};

} // namespace Lumen
