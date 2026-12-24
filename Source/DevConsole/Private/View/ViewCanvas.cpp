/**
 * @file ViewCanvas.cpp
 * @brief Window and font of a view.
 */

#include <View/ViewCanvas.hpp>

#include <Errors/RuntimeErrorConversion.hpp>

#include <Logging/Logger.hpp>

#include <Maths/Scalar.hpp>

#include <Services/WindowService.hpp>

#include <UI/OverlayService.hpp>

LUMEN_LOG_DEFINE_CATEGORY( LogViewCanvas, "ViewCanvas" );

/**
 * Private
 */

namespace
{

Lumen::Runtime::TRuntimeResult<Lumen::UI::FOverlayFont> RequestFont ( Lumen::Runtime::FEngineBus &InBus,
                                                                      const Lumen::FStringView InView ) noexcept
{
    LUMEN_EXPECT( Reply, InBus.Request( Lumen::Topics::Overlay::AcquireFont, Lumen::UI::FOverlayFontRequest{},
                                        Lumen::Runtime::FBusRequestContext{ .Caller = InView } ) );
    return Reply;
}

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FViewCanvas::FViewCanvas ( const FStringView InView ) noexcept : View( InView )
{
    /* */
}

/* */

void Lumen::DevConsole::FViewCanvas::SetWindow ( const FGenericWindowMetrics &InMetrics ) noexcept
{
    /**
     * INFO: A change is remembered even if the scale then comes back: another view may have had the overlay bake its
     *       atlas again meanwhile, and a layer laid out with an older one is not drawn.
     */
    bFontNeeded  = bFontNeeded or bFontRefused or InMetrics.ContentScale != ContentScale;
    ContentScale = InMetrics.ContentScale;
    Extent       = MakeWindowExtent( static_cast<UInt32>( Maths::Max( InMetrics.LogicalSize.X, 0 ) ),
                                     static_cast<UInt32>( Maths::Max( InMetrics.LogicalSize.Y, 0 ) ) );
}

/* */

Lumen::TOptional<Lumen::UI::FOverlayFont> Lumen::DevConsole::FViewCanvas::AcquireFont ( Runtime::FEngineBus &InBus ) noexcept
{
    if ( not bFontNeeded )
    {
        return {};
    }

    Runtime::TRuntimeResult<UI::FOverlayFont> Font = RequestFont( InBus, View );
    bFontNeeded                                    = false;
    bFontRefused                                   = not Font.HasValue();
    if ( bFontRefused ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogViewCanvas, "'{}' has no font at content scale {}: {}", View, ContentScale, Font.Error().Message );
        return {};
    }
    return TOptional<UI::FOverlayFont>( std::move( *Font ) );
}

/* */

const Lumen::FRenderExtent3D &Lumen::DevConsole::FViewCanvas::GetExtent () const noexcept
{
    return Extent;
}
