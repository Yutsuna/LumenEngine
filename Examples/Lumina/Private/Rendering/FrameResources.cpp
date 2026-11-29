/**
 * @file FrameResources.cpp
 * @brief Implements Lumina ping-pong frame resource creation.
 */

#include  <LuminaError.hpp>

#include <Execution/RenderFeature.hpp>
#include <Rendering/FrameResources.hpp>

/**
 * Private
 */

namespace
{

/**
 * @brief Computes the quarter-resolution bloom extent.
 * @param InExtent Accumulation extent.
 */
inline Lumen::FRenderExtent3D BloomExtentFor ( const Lumen::FRenderExtent3D &InExtent ) noexcept
{
    return { .Width  = InExtent.Width / 4U > 0U ? InExtent.Width / 4U : 1U,
             .Height = InExtent.Height / 4U > 0U ? InExtent.Height / 4U : 1U,
             .Depth  = 1U };
}

/**
 * @brief Creates a target texture and view.
 */
inline Lumen::FRenderExtensionExpected CreateTarget ( Lumen::IRenderFeatureHost &InHost,
                                                      const Lumen::FRenderExtent3D &InExtent,
                                                      Lumen::ERenderFormat InFormat,
                                                      Lumen::FRenderTextureRef &OutTexture,
                                                      Lumen::FRenderTextureViewRef &OutView ) noexcept
{
    LUMEN_EXPECT( Texture, InHost.CreateTexture( { .Extent = InExtent, .Format = InFormat } ) );
    LUMEN_EXPECT( View, InHost.CreateTextureView( Texture ) );
    OutTexture = Texture;
    OutView    = View;
    return {};
}

/**
 * @brief Creates a bound set from a layout and writes.
 */
inline Lumen::TRenderExtensionExpected<Lumen::FRenderBindingSetRef>
CreateBoundSet ( Lumen::IRenderFeatureHost &InHost,
                 const Lumen::FRenderBindingLayoutRef &InLayout,
                 Lumen::TSpan<const Lumen::FRenderBindingWrite> InWrites ) noexcept
{
    LUMEN_EXPECT( Set, InHost.CreateBindingSet( InLayout ) );
    LUMEN_TRY_EXPECT_ERROR( InHost.WriteBindingSet( Set, InWrites ) );
    return Set;
}

/**
 * @brief Creates a bound set from a layout and a single write.
 */
inline Lumen::TRenderExtensionExpected<Lumen::FRenderBindingSetRef>
CreateBoundSet ( Lumen::IRenderFeatureHost &InHost,
                 const Lumen::FRenderBindingLayoutRef &InLayout,
                 const Lumen::FRenderBindingWrite &InWrite ) noexcept
{
    return CreateBoundSet( InHost, InLayout, Lumen::TSpan<const Lumen::FRenderBindingWrite>( &InWrite, 1U ) );
}

} // namespace

/**
 * Public
 */

Lumen::FRenderExtensionExpected Lumen::FFrameResources::Initialize ( IRenderFeatureHost &InHost,
                                                                     const FShaderPipelineLibrary &InLibrary,
                                                                     const FRenderExtent3D &InExtent ) noexcept
{
    return Create( InHost, InLibrary, InExtent );
}

Lumen::FRenderExtensionExpected Lumen::FFrameResources::Resize ( IRenderFeatureHost &InHost,
                                                                 const FShaderPipelineLibrary &InLibrary,
                                                                 const FRenderExtent3D &InExtent ) noexcept
{
    if ( InExtent != AccumulationExtent )
    {
        LUMEN_TRY_EXPECT_ERROR( Create( InHost, InLibrary, InExtent ) );
    }
    return {};
}

Lumen::FRenderExtensionExpected Lumen::FFrameResources::Create ( IRenderFeatureHost &InHost,
                                                                 const FShaderPipelineLibrary &InLibrary,
                                                                 const FRenderExtent3D &InExtent ) noexcept
{
    AccumulationExtent = InExtent;
    BloomExtent        = BloomExtentFor( InExtent );

    for ( UInt32 Index = 0U; Index < 2U; ++Index )
    {
        LUMEN_TRY_EXPECT_ERROR( CreateTarget( InHost, AccumulationExtent, ERenderFormat::RGBA32Float, AccumulationTextures[Index],
                                              AccumulationViews[Index] ) );
        LUMEN_TRY_EXPECT_ERROR(
            CreateTarget( InHost, BloomExtent, ERenderFormat::RGBA16Float, BloomTextures[Index], BloomViews[Index] ) );

        const FRenderBindingWrite Single{
            .Slot = 0U, .View = AccumulationViews[Index], .Sampler = InLibrary.GetNearestSampler() };
        LUMEN_EXPECT( PathTrace, CreateBoundSet( InHost, InLibrary.GetOneTextureLayout(), Single ) );
        LUMEN_EXPECT( BloomExtract, CreateBoundSet( InHost, InLibrary.GetOneTextureLayout(), Single ) );

        const FRenderBindingWrite DisplayWrites[] = {
            { .Slot = 0U, .View = AccumulationViews[Index], .Sampler = InLibrary.GetNearestSampler() },
            { .Slot = 1U, .View = BloomViews[0], .Sampler = InLibrary.GetLinearSampler() },
        };
        LUMEN_EXPECT( Display, CreateBoundSet( InHost, InLibrary.GetTwoTextureLayout(), DisplayWrites ) );

        PathTraceBindings[Index]    = PathTrace;
        BloomExtractBindings[Index] = BloomExtract;
        DisplayBindings[Index]      = Display;
    }

    const FRenderBindingWrite Horizontal{ .Slot = 0U, .View = BloomViews[0], .Sampler = InLibrary.GetLinearSampler() };
    const FRenderBindingWrite Vertical{ .Slot = 0U, .View = BloomViews[1], .Sampler = InLibrary.GetLinearSampler() };
    LUMEN_EXPECT( BlurH, CreateBoundSet( InHost, InLibrary.GetOneTextureLayout(), Horizontal ) );
    LUMEN_EXPECT( BlurV, CreateBoundSet( InHost, InLibrary.GetOneTextureLayout(), Vertical ) );
    BlurHorizontalBinding = BlurH;
    BlurVerticalBinding   = BlurV;
    return {};
}

/**
 * Getters
 */

const Lumen::FRenderExtent3D &Lumen::FFrameResources::GetAccumulationExtent () const noexcept
{
    return AccumulationExtent;
}

const Lumen::FRenderExtent3D &Lumen::FFrameResources::GetBloomExtent () const noexcept
{
    return BloomExtent;
}

const Lumen::FRenderTextureRef &Lumen::FFrameResources::GetAccumulationTexture ( UInt32 InIndex ) const noexcept
{
    return AccumulationTextures[InIndex];
}

const Lumen::FRenderTextureViewRef &Lumen::FFrameResources::GetAccumulationView ( UInt32 InIndex ) const noexcept
{
    return AccumulationViews[InIndex];
}

const Lumen::FRenderTextureRef &Lumen::FFrameResources::GetBloomTexture ( UInt32 InIndex ) const noexcept
{
    return BloomTextures[InIndex];
}

const Lumen::FRenderTextureViewRef &Lumen::FFrameResources::GetBloomView ( UInt32 InIndex ) const noexcept
{
    return BloomViews[InIndex];
}

const Lumen::FRenderBindingSetRef &Lumen::FFrameResources::GetPathTraceBinding ( UInt32 InIndex ) const noexcept
{
    return PathTraceBindings[InIndex];
}

const Lumen::FRenderBindingSetRef &Lumen::FFrameResources::GetBloomExtractBinding ( UInt32 InIndex ) const noexcept
{
    return BloomExtractBindings[InIndex];
}

const Lumen::FRenderBindingSetRef &Lumen::FFrameResources::GetDisplayBinding ( UInt32 InIndex ) const noexcept
{
    return DisplayBindings[InIndex];
}

const Lumen::FRenderBindingSetRef &Lumen::FFrameResources::GetBlurHorizontalBinding () const noexcept
{
    return BlurHorizontalBinding;
}

const Lumen::FRenderBindingSetRef &Lumen::FFrameResources::GetBlurVerticalBinding () const noexcept
{
    return BlurVerticalBinding;
}
