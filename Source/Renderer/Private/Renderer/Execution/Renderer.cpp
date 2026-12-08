/**
 * @file Renderer.cpp
 * @brief Public facade: every call forwards to the private session.
 */

#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/Execution/RendererSession.hpp>

/**
 * Public
 */

Lumen::FRenderer::FRenderer () noexcept : Session( MakeUnique<FRendererSession>() )
{
    /* */
}

/* */

Lumen::FRenderer::~FRenderer () noexcept
{
    RequestStop();
    Join();
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderer::Start ( const FRendererDesc &InDesc ) noexcept
{
    return Session->Start( InDesc );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderer::RequestRender ( const UInt64 InFrameIndex ) noexcept
{
    return Session->RequestRender( InFrameIndex );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderer::RequestResize ( const FRenderExtent3D &InExtent ) noexcept
{
    return Session->RequestResize( InExtent );
}

/* */

void Lumen::FRenderer::RequestStop () noexcept
{
    Session->RequestStop();
}

/* */

void Lumen::FRenderer::Join () noexcept
{
    Session->Join();
}

/* */

Lumen::Bool Lumen::FRenderer::IsRunning () const noexcept
{
    return Session->IsRunning();
}

/* */

const Lumen::FString &Lumen::FRenderer::GetDeviceName () const noexcept
{
    return Session->GetDeviceName();
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderer::RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    return Session->RegisterGeometry( InDesc );
}

/* */

Lumen::TOptional<Lumen::TSpan<const Lumen::Byte>> Lumen::FRenderer::GetReadbackData () const noexcept
{
    return Session->GetReadbackData();
}

/* */

void Lumen::FRenderer::SwapStatusBuffers () noexcept
{
    Session->SwapStatusBuffers();
}

/* */

const Lumen::FRenderFrameStatus &Lumen::FRenderer::GetStatus () const noexcept
{
    return Session->GetStatus();
}

/* */

const Lumen::TOptional<Lumen::FRendererError> &Lumen::FRenderer::GetLastError () const noexcept
{
    return Session->GetLastError();
}
