/**
 * @file FrameGraph.cpp
 * @brief Implements the Lumina render graph declaration.
 */

#include <LuminaError.hpp>

#include <Rendering/FrameGraph.hpp>

/**
 * Public
 */

Lumen::FRenderExtensionExpected Lumen::FFrameGraph::Initialize ( IRenderFeatureHost &InHost ) noexcept
{
    Builder = InHost.CreateFrameBuilder( FRenderFrameCapacities{
        .PassCount              = PassCount,
        .ResourceCount          = 5U,
        .ReadCountPerPass       = 2U,
        .WriteCountPerPass      = 1U,
        .DependencyCountPerPass = PassCount,
        .TransitionCount        = 64U,
    } );
    if ( not Builder.IsValid() ) [[unlikely]]
    {
        return MakeUnexpected( MakeRenderError( "Lumina could not create its frame builder." ) );
    }
    return {};
}

Lumen::FRenderExtensionExpected Lumen::FFrameGraph::Declare ( const FFrameResources &InResources,
                                                              const FRenderTextureRef &InTarget,
                                                              const UInt32 InReadIndex,
                                                              const UInt32 InWriteIndex,
                                                              TUniquePtr<IRenderCompiledFrame> &OutCompiled ) noexcept
{
    if ( not Builder.IsValid() ) [[unlikely]]
    {
        return MakeUnexpected( MakeRenderError( "Lumina frame resources are not initialized." ) );
    }

    /**
     * INFO: Reset FrameGraph
     */

    Builder->Reset();
    const auto Import = [this] ( const FRenderTextureRef &InTexture ) noexcept
    {
        return Builder->Import( InTexture );
    };

    /**
     * INFO: Import Textures
     */

    LUMEN_EXPECT( AccumReadResource, Import( InResources.GetAccumulationTexture( InReadIndex ) ) );
    LUMEN_EXPECT( AccumWriteResource, Import( InResources.GetAccumulationTexture( InWriteIndex ) ) );
    LUMEN_EXPECT( Bloom0Resource, Import( InResources.GetBloomTexture( 0U ) ) );
    LUMEN_EXPECT( Bloom1Resource, Import( InResources.GetBloomTexture( 1U ) ) );
    LUMEN_TRY_EXPECT_ERROR( GraphError( Builder->SetTarget( InTarget ) ) );
    LUMEN_EXPECT( TargetResource, Import( InTarget ) );

    /**
     * INFO: Create Passes
     */

    TArray<FRenderFramePassHandle, PassCount> Passes{};
    for ( FRenderFramePassHandle &Pass : Passes )
    {
        LUMEN_EXPECT( CreatedPass, Builder->AddPass( true ) );
        Pass = CreatedPass;
    }

    /**
     * INFO: Connect Passes
     */

    LUMEN_TRY_EXPECT_ERROR( GraphError( Builder->Read( Passes[PathTracePass], AccumReadResource ) ) );
    LUMEN_TRY_EXPECT_ERROR( GraphError( Builder->Write( Passes[PathTracePass], AccumWriteResource ) ) );
    LUMEN_TRY_EXPECT_ERROR( GraphError( Builder->Read( Passes[BloomExtractPass], AccumWriteResource ) ) );
    LUMEN_TRY_EXPECT_ERROR( GraphError( Builder->Write( Passes[BloomExtractPass], Bloom0Resource ) ) );

    for ( UInt32 BlurPass = 0U; BlurPass < 4U; ++BlurPass )
    {
        const Bool bHorizontal            = ( BlurPass % 2U ) == 0U;
        const FRenderFramePassHandle Pass = Passes[BlurHorizontal1 + BlurPass];
        LUMEN_TRY_EXPECT_ERROR( GraphError( Builder->Read( Pass, bHorizontal ? Bloom0Resource : Bloom1Resource ) ) );
        LUMEN_TRY_EXPECT_ERROR( GraphError( Builder->Write( Pass, bHorizontal ? Bloom1Resource : Bloom0Resource ) ) );
    }

    LUMEN_TRY_EXPECT_ERROR( GraphError( Builder->Read( Passes[DisplayPass], AccumWriteResource ) ) );
    LUMEN_TRY_EXPECT_ERROR( GraphError( Builder->Read( Passes[DisplayPass], Bloom0Resource ) ) );
    LUMEN_TRY_EXPECT_ERROR( GraphError( Builder->Write( Passes[DisplayPass], TargetResource ) ) );

    /**
     * INFO: Compile Frame Graph
     */

    OutCompiled = Builder->Compile();
    if ( not OutCompiled.IsValid() ) [[unlikely]]
    {
        return MakeUnexpected( MakeRenderError( "Lumina render graph compilation failed." ) );
    }

    return {};
}
