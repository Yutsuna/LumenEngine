/**
 * @file OverlayRenderFeatureTests.cpp
 * @brief The overlay drawn by a real renderer on the headless OpenGL device, read back pixel by pixel.
 */

#include <Tests/UnitTest.hpp>

#include <HAL/PlatformTime.hpp>

#include <Renderer/Execution/Renderer.hpp>

#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>

#include <UI/FontAtlas.hpp>
#include <UI/OverlayBuilder.hpp>
#include <UI/OverlayRenderFeature.hpp>

#include <format>

namespace Lumen
{

namespace
{

    constexpr UInt32 TargetSize = 64U;

    /** @brief One run of the renderer with the overlay as its only post feature, and the image it produced. */
    struct FOverlayRun final
    {
        TVector<Byte> Pixels;
        Bool bRendered = false;

        /**
         * @return One channel of the pixel at InX, InY counted from the top-left of the image.
         * @details OpenGL reads the target back bottom row first: the readback is flipped to the overlay's own
         *          convention (origin top-left, y down) here.
         */
        UInt32 Channel ( const UInt32 InX, const UInt32 InY, const UInt32 InChannel ) const noexcept
        {
            const USize Row = static_cast<USize>( TargetSize - 1U - InY );
            return static_cast<UInt32>( Pixels[( Row * TargetSize + InX ) * 4ULL + InChannel] );
        }
    };

    UI::FFontAtlas BakeFont ( const UInt32 InPixelHeight = 16U )
    {
        auto Baked =
            UI::FFontAtlas::Bake( { .FontPath = "Lumen/Fonts/JetBrainsMono-Regular.ttf", .PixelHeight = InPixelHeight } );
        LUMEN_CHECK_MSG( Baked.HasValue(), Baked ? "" : Baked.Error().Message.c_str() );
        return std::move( *Baked );
    }

    UI::FOverlayFont MakeFont ( const UI::FFontAtlas &InAtlas, const Float32 InScale = 1.0F )
    {
        return UI::MakeOverlayFont( MakeShared<const UI::FFontAtlas>( InAtlas ), InScale, 0ULL );
    }

    /** @brief Renders InFrame (after InFrameCount frames) over a black 64x64 target. */
    FOverlayRun RenderOverlay ( const UI::FFontAtlas &InAtlas,
                                const UI::FRenderOverlayFrame &InFrame,
                                const UI::FFontAtlas *const InNextAtlas          = nullptr,
                                const UI::FRenderOverlayFrame *const InNextFrame = nullptr )
    {
        FOverlayRun Run;

        const FShaderSetResult Shaders = UI::FOverlayRenderFeature::LoadShaders();
        LUMEN_CHECK_MSG( Shaders.HasValue(), Shaders ? "" : Shaders.Error().Message.c_str() );
        if ( not Shaders )
        {
            return Run;
        }

        FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId = 93001ULL, .FrameIndex = 1ULL } ) );

        const TSharedPtr<UI::FOverlayRenderFeature::FFrameBuffer> Frames = MakeShared<UI::FOverlayRenderFeature::FFrameBuffer>();
        Frames->WriteBuffer( UI::FOverlayRenderPacket{ .Frame = InFrame, .Atlas = MakeShared<const UI::FFontAtlas>( InAtlas ) } );
        const TSharedPtr<UI::FOverlayRenderFeature> Feature =
            MakeShared<UI::FOverlayRenderFeature>( *Shaders, MakeShared<const UI::FFontAtlas>( InAtlas ), Frames );

        FRendererDesc Desc;
        Desc.SnapshotStream  = &Stream;
        Desc.Extent          = { TargetSize, TargetSize, 1U };
        Desc.Backend         = ERendererBackend::OpenGL;
        Desc.CommandCapacity = 16ULL;
        Desc.ProxyCapacity   = 1ULL;
        Desc.AssetCapacity   = 1ULL;
        Desc.Readback        = { static_cast<USize>( TargetSize ) * TargetSize * 4ULL };
        Desc.PostFeatures.push_back(
            { .Name = "Overlay", .Order = 0, .Feature = StaticCastSharedPtr<IRenderFeature>( Feature ) } );

        FRenderer Renderer;
        const TExpected<void, FRendererError> Started = Renderer.Start( Desc );
        LUMEN_CHECK_MSG( Started.HasValue(), Started ? "" : Started.Error().Message.c_str() );
        if ( not Started )
        {
            return Run;
        }

        const auto RenderFrame = [&Renderer] ( const UInt64 InFrameIndex )
        {
            /**
             * INFO: The renderer never blocks: a request arriving while the previous frame is still on the GPU is dropped,
             *       so the frame is asked for again until it is consumed.
             */
            const Float64 Deadline = HAL::FPlatformTime::Seconds() + 5.0;
            while ( HAL::FPlatformTime::Seconds() < Deadline )
            {
                static_cast<void>( Renderer.RequestRender( InFrameIndex ) );
                Renderer.SwapStatusBuffers();
                if ( Renderer.GetStatus().LastConsumedFrame >= InFrameIndex or
                     Renderer.GetStatus().Result == ERenderFrameResult::RHIError )
                {
                    break;
                }
                HAL::FPlatformTime::Sleep( 0.001 );
            }
        };
        RenderFrame( 1ULL );
        if ( InNextAtlas != nullptr and InNextFrame != nullptr )
        {
            Frames->WriteBuffer( UI::FOverlayRenderPacket{
                .Frame = *InNextFrame, .Atlas = MakeShared<const UI::FFontAtlas>( *InNextAtlas ), .FontGeneration = 1ULL } );
            RenderFrame( 2ULL );
        }
        Renderer.RequestStop();
        Renderer.Join();
        if ( const TOptional<FRendererError> &Error = Renderer.GetLastError() )
        {
            LUMEN_CHECK_MSG( false, Error->Message.c_str() );
        }

        const auto Readback = Renderer.GetReadbackData();
        LUMEN_CHECK_HAS_VALUE( Readback );
        if ( Readback )
        {
            Run.Pixels.assign( Readback->begin(), Readback->end() );
            Run.bRendered = true;
        }
        return Run;
    }

} // namespace

LUMEN_INTEGRATION_TEST( OverlayRenderFeature, RectanglesAreDrawnAtTheirPixelsWithPremultipliedBlending )
{
    const UI::FFontAtlas Atlas = BakeFont();
    UI::FOverlayBuilder Builder( MakeFont( Atlas ) );
    Builder.AddRect( { 0.0F, 0.0F }, { 16.0F, 16.0F }, { 1.0F, 0.0F, 0.0F, 1.0F } );
    Builder.AddRect( { 48.0F, 48.0F }, { 16.0F, 16.0F }, { 0.0F, 1.0F, 0.0F, 0.5F } );

    const FOverlayRun Run = RenderOverlay( Atlas, Builder.GetFrame() );
    LUMEN_CHECK_TRUE( Run.bRendered );
    if ( not Run.bRendered )
    {
        return;
    }

    /**
     * INFO: Top-left is pure red; bottom-right is half green over black; the rest keeps the clear color.
     */
    LUMEN_CHECK_TRUE( Run.Channel( 8U, 8U, 0U ) >= 250U );
    LUMEN_CHECK_EQ( Run.Channel( 8U, 8U, 1U ), 0U );
    LUMEN_CHECK_TRUE( Run.Channel( 56U, 56U, 1U ) >= 120U and Run.Channel( 56U, 56U, 1U ) <= 135U );
    LUMEN_CHECK_EQ( Run.Channel( 56U, 56U, 0U ), 0U );
    LUMEN_CHECK_EQ( Run.Channel( 40U, 8U, 0U ), 0U );
    LUMEN_CHECK_EQ( Run.Channel( 8U, 56U, 1U ), 0U );
}

LUMEN_INTEGRATION_TEST( OverlayRenderFeature, WhatLiesBehindShowsThroughTranslucentRectangles )
{
    const UI::FFontAtlas Atlas = BakeFont();
    UI::FOverlayBuilder Builder( MakeFont( Atlas ) );
    Builder.AddRect( { 0.0F, 0.0F }, { 64.0F, 64.0F }, { 1.0F, 0.0F, 0.0F, 1.0F } );
    Builder.AddRect( { 0.0F, 0.0F }, { 32.0F, 64.0F }, { 0.0F, 1.0F, 0.0F, 0.25F } );

    const FOverlayRun Run = RenderOverlay( Atlas, Builder.GetFrame() );
    LUMEN_CHECK_TRUE( Run.bRendered );
    if ( not Run.bRendered )
    {
        return;
    }

    LUMEN_CHECK_TRUE( Run.Channel( 16U, 32U, 0U ) >= 188U and Run.Channel( 16U, 32U, 0U ) <= 194U );
    LUMEN_CHECK_TRUE( Run.Channel( 16U, 32U, 1U ) >= 61U and Run.Channel( 16U, 32U, 1U ) <= 67U );
    LUMEN_CHECK_EQ( Run.Channel( 48U, 32U, 0U ), 255U );
    LUMEN_CHECK_EQ( Run.Channel( 48U, 32U, 1U ), 0U );
}

LUMEN_INTEGRATION_TEST( OverlayRenderFeature, TextKeepsItsBackgroundAroundAndBetweenItsStrokes )
{
    constexpr Maths::FColor Background{ 0.25F, 0.25F, 0.25F, 1.0F };
    constexpr UInt32 BackgroundLevel = 64U;

    const UI::FFontAtlas Atlas = BakeFont( 32U );
    UI::FOverlayBuilder Builder( MakeFont( Atlas ) );
    Builder.AddRect( { 0.0F, 0.0F }, { 64.0F, 64.0F }, Background );
    Builder.AddText( { 4.0F, 4.0F }, "RaS", { 1.0F, 1.0F, 1.0F, 1.0F } );

    const FOverlayRun Run = RenderOverlay( Atlas, Builder.GetFrame() );
    LUMEN_CHECK_TRUE( Run.bRendered );
    if ( not Run.bRendered )
    {
        return;
    }

    /** INFO: White text only lightens its background: any darker pixel is a glyph box written without blending. */
    UInt32 Darker = 0U;
    UInt32 Lit    = 0U;
    for ( UInt32 Y = 0U; Y < TargetSize; ++Y )
    {
        for ( UInt32 X = 0U; X < TargetSize; ++X )
        {
            const UInt32 Level = Run.Channel( X, Y, 0U );
            Darker += Level + 1U < BackgroundLevel ? 1U : 0U;
            Lit += Level > 250U ? 1U : 0U;
        }
    }
    LUMEN_CHECK_EQ( Darker, 0U );
    LUMEN_CHECK_TRUE( Lit > 20U );
}

LUMEN_INTEGRATION_TEST( OverlayRenderFeature, TheScissorClipsADraw )
{
    const UI::FFontAtlas Atlas = BakeFont();
    UI::FOverlayBuilder Builder( MakeFont( Atlas ) );
    Builder.PushScissor( { .X = 8, .Y = 24, .Width = 48U, .Height = 8U } );
    Builder.AddRect( { 0.0F, 0.0F }, { 64.0F, 64.0F }, { 0.0F, 0.0F, 1.0F, 1.0F } );
    Builder.PopScissor();

    const FOverlayRun Run = RenderOverlay( Atlas, Builder.GetFrame() );
    LUMEN_CHECK_TRUE( Run.bRendered );
    if ( not Run.bRendered )
    {
        return;
    }

    LUMEN_CHECK_TRUE( Run.Channel( 32U, 28U, 2U ) >= 250U );
    LUMEN_CHECK_TRUE( Run.Channel( 9U, 24U, 2U ) >= 250U );
    LUMEN_CHECK_TRUE( Run.Channel( 55U, 31U, 2U ) >= 250U );
    LUMEN_CHECK_EQ( Run.Channel( 4U, 28U, 2U ), 0U );
    LUMEN_CHECK_EQ( Run.Channel( 60U, 28U, 2U ), 0U );
    LUMEN_CHECK_EQ( Run.Channel( 32U, 20U, 2U ), 0U );
    LUMEN_CHECK_EQ( Run.Channel( 32U, 36U, 2U ), 0U );
}

LUMEN_INTEGRATION_TEST( OverlayRenderFeature, TextCoversPixelsInsideItsCellsOnly )
{
    const UI::FFontAtlas Atlas = BakeFont();
    UI::FOverlayBuilder Builder( MakeFont( Atlas ) );
    Builder.AddText( { 4.0F, 4.0F }, "MM", { 1.0F, 1.0F, 1.0F, 1.0F } );

    const FOverlayRun Run = RenderOverlay( Atlas, Builder.GetFrame() );
    LUMEN_CHECK_TRUE( Run.bRendered );
    if ( not Run.bRendered )
    {
        return;
    }

    const UInt32 CellRight  = 4U + static_cast<UInt32>( 2.0F * Atlas.GetAdvance() ) + 2U;
    const UInt32 CellBottom = 4U + static_cast<UInt32>( Atlas.GetLineHeight() ) + 2U;
    UInt32 Lit              = 0U;
    for ( UInt32 Y = 0U; Y < TargetSize; ++Y )
    {
        for ( UInt32 X = 0U; X < TargetSize; ++X )
        {
            const Bool bInside = X < CellRight and Y < CellBottom;
            if ( Run.Channel( X, Y, 0U ) > 0U )
            {
                ++Lit;
                LUMEN_CHECK_TRUE( bInside );
            }
        }
    }
    LUMEN_CHECK_TRUE( Lit > 20U );
}

LUMEN_INTEGRATION_TEST( OverlayRenderFeature, ANewAtlasGenerationIsUploadedWithoutRecreatingTheFeature )
{
    const UI::FFontAtlas SmallAtlas = BakeFont();
    const UI::FFontAtlas LargeAtlas = BakeFont( 32U );
    UI::FOverlayBuilder SmallBuilder( MakeFont( SmallAtlas ) );
    SmallBuilder.AddText( { 4.0F, 4.0F }, "MM", { 1.0F, 1.0F, 1.0F, 1.0F } );
    UI::FOverlayBuilder LargeBuilder( MakeFont( LargeAtlas, 2.0F ) );
    LargeBuilder.AddText( { 4.0F, 4.0F }, "MM", { 1.0F, 1.0F, 1.0F, 1.0F } );

    const FOverlayRun Run = RenderOverlay( SmallAtlas, SmallBuilder.GetFrame(), &LargeAtlas, &LargeBuilder.GetFrame() );
    LUMEN_CHECK_TRUE( Run.bRendered );
    if ( not Run.bRendered )
    {
        return;
    }

    UInt32 MinY = TargetSize;
    UInt32 MaxY = 0U;
    UInt32 Lit  = 0U;
    for ( UInt32 Y = 0U; Y < TargetSize; ++Y )
    {
        for ( UInt32 X = 0U; X < TargetSize; ++X )
        {
            if ( Run.Channel( X, Y, 0U ) > 0U )
            {
                MinY = Maths::Min( MinY, Y );
                MaxY = Maths::Max( MaxY, Y );
                ++Lit;
            }
        }
    }
    LUMEN_CHECK_TRUE( Lit > 20U );
    const Float32 ObservedHeight = static_cast<Float32>( MaxY - MinY + 1U );
    LUMEN_CHECK_MSG( ObservedHeight > SmallAtlas.FindGlyph( 'M' ).Size.Y + 4.0F,
                     std::format( "Observed glyph height {}, small {}, lit {}, rows {}..{}.", ObservedHeight,
                                  SmallAtlas.FindGlyph( 'M' ).Size.Y, Lit, MinY, MaxY )
                         .c_str() );
}

LUMEN_INTEGRATION_TEST( OverlayRenderFeature, GradientsInterpolateBetweenTheirEndpointColors )
{
    const UI::FFontAtlas Atlas = BakeFont();
    UI::FOverlayBuilder Builder( MakeFont( Atlas ) );
    Builder.AddHorizontalGradient( { 0.0F, 0.0F }, { 64.0F, 32.0F }, { 0.0F, 0.0F, 1.0F, 1.0F }, { 1.0F, 0.0F, 0.0F, 1.0F } );
    Builder.AddVerticalGradient( { 0.0F, 32.0F }, { 64.0F, 32.0F }, { 0.0F, 0.0F, 0.0F, 1.0F }, { 0.0F, 1.0F, 0.0F, 1.0F } );

    const FOverlayRun Run = RenderOverlay( Atlas, Builder.GetFrame() );
    LUMEN_CHECK_TRUE( Run.bRendered );
    if ( not Run.bRendered )
    {
        return;
    }

    /** NOTE: The top half runs from blue on the left to red on the right. */
    LUMEN_CHECK_TRUE( Run.Channel( 4U, 8U, 2U ) >= 220U );
    LUMEN_CHECK_TRUE( Run.Channel( 4U, 8U, 0U ) <= 30U );
    const UInt32 MiddleRed  = Run.Channel( 32U, 8U, 0U );
    const UInt32 MiddleBlue = Run.Channel( 32U, 8U, 2U );
    LUMEN_CHECK_TRUE( MiddleRed >= 118U and MiddleRed <= 138U );
    LUMEN_CHECK_TRUE( MiddleBlue >= 118U and MiddleBlue <= 138U );
    LUMEN_CHECK_EQ( Run.Channel( 32U, 8U, 1U ), 0U );
    LUMEN_CHECK_TRUE( Run.Channel( 60U, 8U, 0U ) >= 220U );
    LUMEN_CHECK_TRUE( Run.Channel( 60U, 8U, 2U ) <= 30U );

    /** NOTE: The bottom half runs from black at the top to green at the bottom. */
    LUMEN_CHECK_TRUE( Run.Channel( 32U, 33U, 1U ) <= 25U );
    const UInt32 MiddleGreen = Run.Channel( 32U, 48U, 1U );
    LUMEN_CHECK_TRUE( MiddleGreen >= 115U and MiddleGreen <= 145U );
    LUMEN_CHECK_EQ( Run.Channel( 32U, 48U, 0U ), 0U );
    LUMEN_CHECK_EQ( Run.Channel( 32U, 48U, 2U ), 0U );
    LUMEN_CHECK_TRUE( Run.Channel( 32U, 62U, 1U ) >= 225U );
}

LUMEN_INTEGRATION_TEST( OverlayRenderFeature, AnEmptyFrameLeavesTheImageUntouched )
{
    const UI::FFontAtlas Atlas = BakeFont();
    const UI::FRenderOverlayFrame Empty;

    const FOverlayRun Run = RenderOverlay( Atlas, Empty );
    LUMEN_CHECK_TRUE( Run.bRendered );
    for ( UInt32 Y = 0U; Y < TargetSize and Run.bRendered; ++Y )
    {
        for ( UInt32 X = 0U; X < TargetSize; ++X )
        {
            LUMEN_CHECK_EQ( Run.Channel( X, Y, 0U ) + Run.Channel( X, Y, 1U ) + Run.Channel( X, Y, 2U ), 0U );
        }
    }
}

} // namespace Lumen
