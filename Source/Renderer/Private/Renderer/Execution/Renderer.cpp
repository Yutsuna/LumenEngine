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

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderer::RequestEnvironmentUpdate ( const FRenderEnvironment &InEnvironment ) noexcept
{
    return Session->RequestEnvironmentUpdate( InEnvironment );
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

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderer::RequestTechnique ( const ERenderTechnique InTechnique ) noexcept
{
    return Session->RequestTechnique( InTechnique );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderer::RequestSettings ( const FRenderSettings &InSettings ) noexcept
{
    return Session->RequestSettings( InSettings );
}

/* */

Lumen::FRenderSettings Lumen::FRenderer::GetSettings () const noexcept
{
    return Session->GetSettings();
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderer::RequestAddPostFeature ( FRenderPostFeature InFeature ) noexcept
{
    return Session->RequestAddPostFeature( std::move( InFeature ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderer::RequestRemovePostFeature ( const FStringView InName ) noexcept
{
    return Session->RequestRemovePostFeature( InName );
}

/* */

void Lumen::FRenderer::Shutdown () noexcept
{
    RequestStop();
    Join();
    Session.Reset();
    Session = MakeUnique<FRendererSession>();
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

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderer::RegisterMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept
{
    return Session->RegisterMaterial( InDesc );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderer::RequestCreateGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    return Session->RequestCreateGeometry( InDesc );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderer::RequestCreateMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept
{
    return Session->RequestCreateMaterial( InDesc );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderer::RequestReleaseGeometry ( const FRenderGeometryId InId ) noexcept
{
    return Session->RequestReleaseGeometry( InId );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderer::RequestReleaseMaterial ( const FRenderMaterialId InId ) noexcept
{
    return Session->RequestReleaseMaterial( InId );
}

/* */

Lumen::TVector<Lumen::FRenderAssetFailure> Lumen::FRenderer::DrainAssetFailures () noexcept
{
    return Session->DrainAssetFailures();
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
