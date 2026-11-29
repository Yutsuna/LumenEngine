/**
 * @file RenderSession.cpp
 * @brief Implements Lumina render session setup.
 */

#include <Rendering/RenderSession.hpp>

#include <LogLumina.hpp>
#include <Rendering/PathTracerExtension.hpp>

#include <utility>

namespace
{

/**
 * @brief Creates an initialization-stage render session failure.
 * @param InMessage Human-readable failure description.
 */
Lumen::TUnexpected<Lumen::Launch::FLaunchError> SessionFailure ( const Lumen::FStringView InMessage ) noexcept
{
    return Lumen::Launch::LaunchFailure( Lumen::Launch::ELaunchStage::Init, Lumen::Launch::ELaunchErrorCode::ModuleCreationFailed,
                                         InMessage );
}

} // namespace

/**
 * Public
 */

Lumen::FLuminaRenderSession::FLuminaRenderSession ( Launch::FWorldHandle &InWorld ) noexcept : World( &InWorld )
{
    /* */
}

Lumen::Launch::TLaunchResult<void> Lumen::FLuminaRenderSession::Open ( Launch::IRenderService &InRenderer ) noexcept
{
    auto Opened = InRenderer.OpenSession( Launch::FRenderSessionDesc{
        .World    = World,
        .Feature  = MakeShared<FLuminaPathTracerExtension>(),
        .Readback = Launch::ERenderReadbackPolicy::WhenHeadless,
    } );
    if ( not Opened )
    {
        LUMEN_LOG_ERROR( LogLumina, "Lumina renderer failed to start with error {}.", static_cast<UInt32>( Opened.Error() ) );
        return SessionFailure( "Lumina could not start its path-tracing renderer" );
    }
    Session = std::move( *Opened );
    return {};
}
