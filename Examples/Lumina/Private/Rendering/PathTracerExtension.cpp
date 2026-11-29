/**
 * @file PathTracerExtension.cpp
 * @brief Implements Lumina path-tracing frame orchestration.
 */

#include <LuminaError.hpp>

#include <Rendering/PathTracerExtension.hpp>

#include <Rendering/Passes/BloomBlurPass.hpp>
#include <Rendering/Passes/BloomExtractPass.hpp>
#include <Rendering/Passes/DisplayPass.hpp>
#include <Rendering/Passes/PathTracePass.hpp>

/**
 * Public
 */

Lumen::FRenderExtent3D Lumen::FLuminaPathTracerExtension::ScaleExtent ( const FRenderExtent3D &InExtent ) const noexcept
{
    const UInt32 Width  = bSoftwareAdapter ? InExtent.Width / 2U : InExtent.Width;
    const UInt32 Height = bSoftwareAdapter ? InExtent.Height / 2U : InExtent.Height;
    return { .Width = Width > 0U ? Width : 1U, .Height = Height > 0U ? Height : 1U, .Depth = 1U };
}

Lumen::FRenderExtensionExpected Lumen::FLuminaPathTracerExtension::Initialize ( IRenderFeatureHost &InHost,
                                                                                const FRenderExtent3D &InExtent ) noexcept
{
    Host             = &InHost;
    bSoftwareAdapter = InHost.GetCapabilities().bSoftwareAdapter;

    LUMEN_TRY_EXPECT_ERROR( Library.Initialize( InHost ) );
    LUMEN_TRY_EXPECT_ERROR( Graph.Initialize( InHost ) );
    return Resources.Initialize( InHost, Library, ScaleExtent( InExtent ) );
}

Lumen::FRenderExtensionExpected Lumen::FLuminaPathTracerExtension::Resize ( const FRenderExtent3D &InExtent ) noexcept
{
    if ( Host == nullptr )
    {
        return MakeUnexpected( MakeRenderError( "Lumina render feature is not initialized." ) );
    }
    LUMEN_TRY_EXPECT_ERROR( Resources.Resize( *Host, Library, ScaleExtent( InExtent ) ) );
    Accumulation.Reset();
    return {};
}

Lumen::FRenderExtensionExpected
Lumen::FLuminaPathTracerExtension::Record ( const FRenderFrameExtensionContext &InContext ) noexcept
{
    if ( Host == nullptr )
    {
        return MakeUnexpected( MakeRenderError( "Lumina render feature is not initialized." ) );
    }
    LUMEN_TRY_EXPECT_ERROR( Accumulation.ApplyCamera( InContext.Snapshot ) );

    const UInt32 ReadIndex                          = Accumulation.GetReadIndex();
    const UInt32 WriteIndex                         = Accumulation.GetWriteIndex();
    const UInt64 SampleCount                        = Accumulation.GetSampleCount();
    const FPathTraceConstants PathConstants         = Accumulation.MakePathConstants( Resources.GetAccumulationExtent() );
    const FPostProcessConstants NextSampleConstants = Accumulation.MakeNextSampleConstants();
    InContext.Status.ExtensionFrameCount            = SampleCount;

    TUniquePtr<IRenderCompiledFrame> Compiled;
    LUMEN_TRY_EXPECT_ERROR( Graph.Declare( Resources, InContext.TargetTexture, ReadIndex, WriteIndex, Compiled ) );

    LUMEN_TRY_EXPECT_ERROR( FPathTracePass::Record( *Compiled, InContext.Encoder, FFrameGraph::PathTracePass,
                                                    Library.GetPathTracePipeline(), Resources.GetPathTraceBinding( ReadIndex ),
                                                    Resources.GetAccumulationView( WriteIndex ),
                                                    Resources.GetAccumulationExtent(), PathConstants ) );
    ++InContext.Status.DrawCallCount;

    LUMEN_TRY_EXPECT_ERROR(
        FBloomExtractPass::Record( *Compiled, InContext.Encoder, FFrameGraph::BloomExtractPass, Library.GetBloomExtractPipeline(),
                                   Resources.GetBloomExtractBinding( WriteIndex ), Resources.GetBloomView( 0U ),
                                   Resources.GetBloomExtent(), NextSampleConstants ) );
    ++InContext.Status.DrawCallCount;

    for ( UInt32 PassOrdinal = FFrameGraph::BlurHorizontal1; PassOrdinal <= FFrameGraph::BlurVertical2; ++PassOrdinal )
    {
        const Bool bHorizontal = ( PassOrdinal % 2U ) == 0U;
        const Float32 Scale    = PassOrdinal <= FFrameGraph::BlurVertical1 ? 1.0F : 2.2F;
        const FPostProcessConstants Constants{ .Values = bHorizontal ? Maths::FVec4f( Scale, 0.0F, 0.0F, 0.0F )
                                                                     : Maths::FVec4f( 0.0F, Scale, 0.0F, 0.0F ) };
        LUMEN_TRY_EXPECT_ERROR( FBloomBlurPass::Record(
            *Compiled, InContext.Encoder, PassOrdinal, Library.GetBloomBlurPipeline(),
            bHorizontal ? Resources.GetBlurHorizontalBinding() : Resources.GetBlurVerticalBinding(),
            bHorizontal ? Resources.GetBloomView( 1U ) : Resources.GetBloomView( 0U ), Resources.GetBloomExtent(), Constants ) );
        ++InContext.Status.DrawCallCount;
    }

    const FPostProcessConstants DisplayConstants{
        .Values = Maths::FVec4f( static_cast<Float32>( SampleCount + 1ULL ), static_cast<Float32>( InContext.Extent.Width ),
                                 static_cast<Float32>( InContext.Extent.Height ), 0.0F ) };
    LUMEN_TRY_EXPECT_ERROR( FDisplayPass::Record( *Compiled, InContext.Encoder, FFrameGraph::DisplayPass,
                                                  Library.GetDisplayPipeline(), Resources.GetDisplayBinding( WriteIndex ),
                                                  InContext.TargetView, InContext.Extent, DisplayConstants ) );
    ++InContext.Status.DrawCallCount;
    return {};
}

void Lumen::FLuminaPathTracerExtension::Commit ( const UInt64 LUMEN_UNUSED InTimelineValue,
                                                 FRenderFrameStatus &InOutStatus ) noexcept
{
    Accumulation.Commit();
    InOutStatus.ExtensionFrameCount = Accumulation.GetSampleCount();
}
