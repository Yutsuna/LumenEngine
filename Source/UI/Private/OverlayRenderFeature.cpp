/**
 * @file OverlayRenderFeature.cpp
 * @brief Records the overlay frame as one alpha-blended, scissored pass over the finished target.
 */

#include <UI/OverlayRenderFeature.hpp>

#include <Filesystem/Path.hpp>

#include <Maths/Scalar.hpp>

#include <Renderer/Execution/RenderFrameBuilder.hpp>

/**
 * Private
 */

namespace
{

constexpr Lumen::USize InitialVertexCapacity = 4096ULL;
constexpr Lumen::USize InitialIndexCapacity  = 6144ULL;

constexpr Lumen::UInt32 AtlasBindingSlot = 0U;

constexpr Lumen::FStringView OverlayProgramName       = "Overlay";
constexpr Lumen::FStringView OverlayProgramsDirectory = "Lumen/Overlay/Programs";
constexpr Lumen::FStringView OverlayBlockName         = "LumenOverlay";
constexpr Lumen::FStringView OverlayBlockInstance     = "Frame";

} // namespace

/**
 * Public
 */

Lumen::FShaderSetResult Lumen::UI::FOverlayRenderFeature::LoadShaders () noexcept
{
    const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
    if ( not ExecutableDirectory ) [[unlikely]]
    {
        FShaderCompileError Failure;
        Failure.Message = "The overlay cannot locate the executable directory holding its shaders.";
        return MakeUnexpected( std::move( Failure ) );
    }

    FShaderProgramLoaderConfig LoaderConfig;
    LoaderConfig.SearchRoots.push_back( ExecutableDirectory->ToString() );
    FShaderProgramLoader Loader( std::move( LoaderConfig ) );

    FDirectoryProgramDesc Program;
    Program.Name                = FString( OverlayProgramName );
    Program.ProgramsDirectory   = FString( OverlayProgramsDirectory );
    Program.InlineBlockName     = FString( OverlayBlockName );
    Program.InlineBlockInstance = FString( OverlayBlockInstance );
    Program.InlineBlockBinding  = 0U;
    Program.InlineBlockSize     = sizeof( FOverlayFrameConstants );
    return Loader.LoadDirectoryProgram( Program );
}

/* */

Lumen::UI::FOverlayRenderFeature::FOverlayRenderFeature ( TSharedPtr<const FRenderShaderSet> InShaders,
                                                          TSharedPtr<const FFontAtlas> InAtlas,
                                                          TSharedPtr<FFrameBuffer> InFrames,
                                                          const UInt64 InAtlasGeneration ) noexcept
    : Shaders( std::move( InShaders ) ), Atlas( std::move( InAtlas ) ), Frames( std::move( InFrames ) ),
      AtlasGeneration( InAtlasGeneration )
{
    /* */
}

/* */

Lumen::FRenderExtensionExpected Lumen::UI::FOverlayRenderFeature::Initialize ( IRenderFeatureHost &InHost,
                                                                               const FRenderExtent3D & /** InExtent */ ) noexcept
{
    if ( not Shaders or not Atlas or not Frames ) [[unlikely]]
    {
        return MakeRenderInvalidDesc( "The overlay feature needs a shader set, an atlas and a frame mailbox." );
    }

    /**
     * INFO: Re-initialization on a new device starts from scratch: nothing created on the previous one survives.
     */
    Pipeline.Reset();
    AtlasBindings.Reset();
    VertexBuffer.Reset();
    IndexBuffer.Reset();
    VertexCapacity = 0ULL;
    IndexCapacity  = 0ULL;

    constexpr USize ConstantBytes = sizeof( FOverlayFrameConstants );
    LUMEN_EXPECT( VertexShader, InHost.CreateShader( { .Stage               = ERenderShaderStage::Vertex,
                                                       .Format              = Shaders->Format,
                                                       .EntryPoint          = Shaders->VertexEntryPoint,
                                                       .Bytecode            = Lumen::AsBytes( Shaders->VertexBytecode.data(),
                                                                                              Shaders->VertexBytecode.size() ),
                                                       .InlineConstantBytes = ConstantBytes } ) );
    LUMEN_EXPECT( PixelShader, InHost.CreateShader(
                                   { .Stage      = ERenderShaderStage::Pixel,
                                     .Format     = Shaders->Format,
                                     .EntryPoint = Shaders->PixelEntryPoint,
                                     .Bytecode   = Lumen::AsBytes( Shaders->PixelBytecode.data(), Shaders->PixelBytecode.size() ),
                                     .InlineConstantBytes = ConstantBytes } ) );

    LUMEN_EXPECT_INTO( Sampler, InHost.CreateSampler( { .MinFilter = ERenderFilter::Nearest,
                                                        .MagFilter = ERenderFilter::Nearest,
                                                        .MipFilter = ERenderFilter::Nearest } ) );
    LUMEN_EXPECT_INTO( BindingLayout,
                       InHost.CreateBindingLayout( { .Entries = { { .Slot   = AtlasBindingSlot,
                                                                    .Type   = ERenderBindingType::CombinedTextureSampler,
                                                                    .Stages = ERenderShaderStage::Pixel } } } ) );
    LUMEN_EXPECT( PipelineLayout,
                  InHost.CreatePipelineLayout( { .BindingLayouts  = { BindingLayout },
                                                 .InlineConstants = { { .Offset = 0U,
                                                                        .Size   = static_cast<UInt32>( ConstantBytes ),
                                                                        .Stages = ERenderShaderStage::AllGraphics } } } ) );

    FRenderGraphicsPipelineDesc PipelineDesc;
    PipelineDesc.VertexShader     = VertexShader;
    PipelineDesc.PixelShader      = PixelShader;
    PipelineDesc.Layout           = PipelineLayout;
    PipelineDesc.ColorFormats     = { ERenderFormat::RGBA8Unorm };
    PipelineDesc.VertexAttributes = {
        { .Location = 0U,
          .Format   = ERenderFormat::RG32Float,
          .Offset   = static_cast<UInt32>( offsetof( FOverlayVertex, Position ) ) },
        { .Location = 1U, .Format = ERenderFormat::RG32Float, .Offset = static_cast<UInt32>( offsetof( FOverlayVertex, UV ) ) },
        { .Location = 2U,
          .Format   = ERenderFormat::RGBA32Float,
          .Offset   = static_cast<UInt32>( offsetof( FOverlayVertex, Color ) ) },
    };
    PipelineDesc.VertexStride    = static_cast<UInt32>( sizeof( FOverlayVertex ) );
    PipelineDesc.Blend           = FRenderBlendState::PremultipliedAlpha();
    PipelineDesc.bDynamicScissor = true;
    LUMEN_EXPECT_INTO( Pipeline, InHost.CreateGraphicsPipeline( PipelineDesc ) );

    LUMEN_TRY( RebuildAtlas( InHost, Atlas ) );
    LUMEN_TRY( EnsureCapacity( InHost, FRenderOverlayFrame{} ) );
    return {};
}

/* */

Lumen::FRenderExtensionExpected
Lumen::UI::FOverlayRenderFeature::Record ( const FRenderFrameExtensionContext &InContext ) noexcept
{
    if ( not Frames ) [[unlikely]]
    {
        return MakeRenderRecordFailed( "The overlay feature was recorded without a frame mailbox." );
    }

    /**
     * INFO: Only this thread swaps the read side. Without a newer frame the previous one stays in the read slot,
     *       so a layer keeps showing until it is replaced.
     */
    if ( Frames->IsDirty() )
    {
        Frames->SwapReadBuffers();
    }
    const FOverlayRenderPacket &Packet = Frames->ReadBuffer();
    const FRenderOverlayFrame &Frame   = Packet.Frame;
    if ( Frame.IsEmpty() or InContext.Extent.Width == 0U or InContext.Extent.Height == 0U )
    {
        return {};
    }
    if ( Packet.Atlas and ( Packet.FontGeneration != AtlasGeneration or Packet.Atlas != Atlas ) )
    {
        LUMEN_TRY( RebuildAtlas( InContext.Host, Packet.Atlas ) );
        AtlasGeneration = Packet.FontGeneration;
    }

    LUMEN_TRY( EnsureCapacity( InContext.Host, Frame ) );
    LUMEN_TRY( InContext.Host.WriteBuffer( VertexBuffer, 0ULL, Lumen::AsBytes( Frame.Vertices.data(), Frame.Vertices.size() ) ) );
    LUMEN_TRY( InContext.Host.WriteBuffer( IndexBuffer, 0ULL, Lumen::AsBytes( Frame.Indices.data(), Frame.Indices.size() ) ) );

    TUniquePtr<IRenderFrameBuilder> Builder = InContext.Host.CreateFrameBuilder(
        { .PassCount = 1U, .ResourceCount = 1U, .WriteCountPerPass = 1U, .TransitionCount = 4U } );
    if ( not Builder ) [[unlikely]]
    {
        return MakeRenderRecordFailed( "The overlay could not create a frame builder." );
    }
    LUMEN_EXPECT( Imported, Builder->Import( InContext.TargetTexture ) );
    LUMEN_TRY( Builder->SetTarget( InContext.TargetTexture ) );
    LUMEN_EXPECT( Pass, Builder->AddPass( true ) );
    LUMEN_TRY( Builder->Write( Pass, Imported ) );
    const TUniquePtr<IRenderCompiledFrame> Compiled = Builder->Compile();
    if ( not Compiled ) [[unlikely]]
    {
        return MakeRenderRecordFailed( "The overlay frame did not compile." );
    }

    const FRenderExtent3D Extent = InContext.Extent;
    const FOverlayFrameConstants Constants{ .ScaleX  = 2.0F / static_cast<Float32>( Extent.Width ),
                                            .ScaleY  = -2.0F / static_cast<Float32>( Extent.Height ),
                                            .OffsetX = -1.0F,
                                            .OffsetY = 1.0F };
    const FRenderPassBody Body = [&] ( IRenderPassEncoder &InEncoder ) noexcept -> FRenderExtensionExpected
    {
        LUMEN_TRY( InEncoder.SetPipeline( Pipeline ) );
        LUMEN_TRY( InEncoder.BindSet( AtlasBindingSlot, AtlasBindings ) );
        LUMEN_TRY( InEncoder.SetConstants( ERenderShaderStage::AllGraphics, 0U, Lumen::AsBytes( &Constants, 1ULL ) ) );
        LUMEN_TRY( InEncoder.SetVertexBuffer( VertexBuffer, 0ULL ) );
        LUMEN_TRY( InEncoder.SetIndexBuffer( IndexBuffer, 0ULL ) );

        for ( const FOverlayDraw &Draw : Frame.Draws )
        {
            const FRenderRect2D Full{ .X = 0, .Y = 0, .Width = Extent.Width, .Height = Extent.Height };
            const FRenderRect2D Scissor = Draw.bScissored ? Draw.Scissor.Intersect( Full ) : Full;
            if ( not Scissor.IsValid() or Draw.IndexCount == 0U )
            {
                continue;
            }
            LUMEN_TRY( InEncoder.SetScissor( Scissor ) );
            LUMEN_TRY( InEncoder.DrawIndexed( Draw.IndexCount, Draw.FirstIndex, 0 ) );
        }
        return {};
    };
    return Compiled->RecordPassScope( InContext.Encoder, Pass.Ordinal, InContext.TargetView, Extent, ERenderLoadOp::Load, Body );
}

/**
 * Private
 */

Lumen::FRenderExtensionExpected
Lumen::UI::FOverlayRenderFeature::RebuildAtlas ( IRenderFeatureHost &InHost,
                                                 const TSharedPtr<const FFontAtlas> &InAtlas ) noexcept
{
    if ( not InAtlas ) [[unlikely]]
    {
        return MakeRenderInvalidDesc( "The overlay cannot upload an empty font atlas." );
    }

    LUMEN_EXPECT( Texture, InHost.CreateTexture( { .Extent = { InAtlas->GetWidth(), InAtlas->GetHeight(), 1U },
                                                   .Format = ERenderFormat::R8Unorm } ) );
    LUMEN_TRY( InHost.WriteTexture( Texture, InAtlas->GetTexels() ) );
    LUMEN_EXPECT( View, InHost.CreateTextureView( Texture ) );
    LUMEN_EXPECT( NewBindings, InHost.CreateBindingSet( BindingLayout ) );
    const FRenderBindingWrite AtlasWrite{ .Slot = AtlasBindingSlot, .View = View, .Sampler = Sampler };
    LUMEN_TRY( InHost.WriteBindingSet( NewBindings, TSpan<const FRenderBindingWrite>( &AtlasWrite, 1U ) ) );

    AtlasBindings = std::move( NewBindings );
    Atlas         = InAtlas;
    return {};
}

/* */

Lumen::FRenderExtensionExpected Lumen::UI::FOverlayRenderFeature::EnsureCapacity ( IRenderFeatureHost &InHost,
                                                                                   const FRenderOverlayFrame &InFrame ) noexcept
{
    if ( not VertexBuffer or InFrame.Vertices.size() > VertexCapacity )
    {
        USize Capacity = Maths::Max( VertexCapacity, InitialVertexCapacity );
        while ( Capacity < InFrame.Vertices.size() )
        {
            Capacity *= 2ULL;
        }
        LUMEN_EXPECT_INTO( VertexBuffer, InHost.CreateBuffer( { .Size  = Capacity * sizeof( FOverlayVertex ),
                                                                .Usage = ERenderBufferUsage::Vertex } ) );
        VertexCapacity = Capacity;
    }
    if ( not IndexBuffer or InFrame.Indices.size() > IndexCapacity )
    {
        USize Capacity = Maths::Max( IndexCapacity, InitialIndexCapacity );
        while ( Capacity < InFrame.Indices.size() )
        {
            Capacity *= 2ULL;
        }
        LUMEN_EXPECT_INTO( IndexBuffer,
                           InHost.CreateBuffer( { .Size = Capacity * sizeof( UInt32 ), .Usage = ERenderBufferUsage::Index } ) );
        IndexCapacity = Capacity;
    }
    return {};
}
