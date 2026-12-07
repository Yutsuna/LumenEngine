/**
 * @file RenderGraphContext.cpp
 * @brief Implements transient binding and deferred RHI barrier materialization.
 */

#include <Renderer/Graph/RenderGraphContext.hpp>
#include <Renderer/Graph/RenderGraphTransition.hpp>

#include <Algo/ForEach.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

/** @brief A materialized buffer must cover the declared creation parameters before it may be bound. */
inline Lumen::Bool IsCompatible ( const Lumen::RHI::FRHIBufferDesc &InDeclared,
                                  const Lumen::RHI::FRHIBufferDesc &InActual ) noexcept
{
    return InActual.Size >= InDeclared.Size and ( InActual.Usage & InDeclared.Usage ) == InDeclared.Usage and
           InActual.MemoryClass == InDeclared.MemoryClass and InActual.InitialState == InDeclared.InitialState;
}

/* */

/** @brief A materialized texture must match the declared immutable parameters before it may be bound. */
inline Lumen::Bool IsCompatible ( const Lumen::RHI::FRHITextureDesc &InDeclared,
                                  const Lumen::RHI::FRHITextureDesc &InActual ) noexcept
{
    return InActual.Extent.X == InDeclared.Extent.X and InActual.Extent.Y == InDeclared.Extent.Y and
           InActual.Extent.Z == InDeclared.Extent.Z and InActual.Format == InDeclared.Format and
           InActual.MipCount == InDeclared.MipCount and InActual.LayerCount == InDeclared.LayerCount and
           InActual.SampleCount == InDeclared.SampleCount and ( InActual.Usage & InDeclared.Usage ) == InDeclared.Usage and
           InActual.MemoryClass == InDeclared.MemoryClass and InActual.InitialState == InDeclared.InitialState;
}

/* */

inline Lumen::FRenderError MakeDescriptorError ( const Lumen::FRenderResourceHandle InResource ) noexcept
{
    return Lumen::FRenderError{ .Code = Lumen::ERenderErrorCode::InvalidResourceDescriptor, .ResourceIndex = InResource.Index };
}

/* */

inline Lumen::FRenderError MakeBindingError ( const Lumen::ERenderErrorCode InCode,
                                              const Lumen::FRenderResourceHandle InResource ) noexcept
{
    return Lumen::FRenderError{ .Code = InCode, .ResourceIndex = InResource.Index };
}

} // namespace

/**
 * Public
 */

Lumen::FRenderGraphContext::FRenderGraphContext ( FCompiledRenderGraph &&InGraph ) noexcept : Graph( std::move( InGraph ) )
{
    /**
     * INFO: Initialize the resource bindings from the compiled graph resources.
     */

    Bindings.reserve( Graph.GetResources().size() );
    Algo::ForEach( Graph.GetResources(), [&] ( const FRenderResource &Resource )
    {
        Bindings.push_back( Resource.Binding );
    } );
}

/* */

Lumen::FRenderExpected Lumen::FRenderGraphContext::BindTransient ( const FRenderResourceHandle InResource,
                                                                   TSharedRef<RHI::IRHIBuffer> InBuffer ) noexcept
{
    /**
     * INFO: Validate the resource handle and check that it accepts a transient buffer binding.
     */

    LUMEN_EXPECT( Resource, Graph.GetResource( InResource ) );
    if ( Resource->bImported ) [[unlikely]]
    {
        return MakeUnexpected<FRenderError>( MakeBindingError( ERenderErrorCode::InvalidAccess, InResource ) );
    }

    if ( not Resource->bActive ) [[unlikely]]
    {
        return MakeUnexpected<FRenderError>( MakeBindingError( ERenderErrorCode::ResourceCulled, InResource ) );
    }

    if ( not std::holds_alternative<RHI::FRHIBufferDesc>( Resource->Desc.Creation ) ) [[unlikely]]
    {
        return MakeUnexpected<FRenderError>( MakeBindingError( ERenderErrorCode::ResourceTypeMismatch, InResource ) );
    }

    /**
     * INFO: Check that the materialized buffer is compatible with the declared descriptor.
     */

    if ( not IsCompatible( std::get<RHI::FRHIBufferDesc>( Resource->Desc.Creation ), InBuffer->GetDesc() ) ) [[unlikely]]
    {
        return MakeUnexpected<FRenderError>( MakeDescriptorError( InResource ) );
    }

    /**
     * INFO: Bind the materialized buffer to the resource.
     */

    Bindings.at( InResource.Index ).Resource = TSharedPtr<RHI::IRHIBuffer>( InBuffer );
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FRenderGraphContext::BindTransient ( const FRenderResourceHandle InResource,
                                                                   TSharedRef<RHI::IRHITexture> InTexture ) noexcept
{
    /**
     * INFO: Validate the resource handle and check that it accepts a transient texture binding.
     */

    LUMEN_EXPECT( Resource, Graph.GetResource( InResource ) );
    if ( Resource->bImported ) [[unlikely]]
    {
        return MakeUnexpected<FRenderError>( MakeBindingError( ERenderErrorCode::InvalidAccess, InResource ) );
    }
    if ( not Resource->bActive ) [[unlikely]]
    {
        return MakeUnexpected<FRenderError>( MakeBindingError( ERenderErrorCode::ResourceCulled, InResource ) );
    }
    if ( not std::holds_alternative<RHI::FRHITextureDesc>( Resource->Desc.Creation ) ) [[unlikely]]
    {
        return MakeUnexpected<FRenderError>( MakeBindingError( ERenderErrorCode::ResourceTypeMismatch, InResource ) );
    }

    /**
     * INFO: Check that the materialized texture is compatible with the declared descriptor.
     */

    if ( not IsCompatible( std::get<RHI::FRHITextureDesc>( Resource->Desc.Creation ), InTexture->GetDesc() ) ) [[unlikely]]
    {
        return MakeUnexpected<FRenderError>( MakeDescriptorError( InResource ) );
    }

    /**
     * INFO: Bind the materialized texture to the resource.
     */

    Bindings.at( InResource.Index ).Resource = TSharedPtr<RHI::IRHITexture>( InTexture );
    return {};
}

/* */

Lumen::TExpected<Lumen::FRenderResourceBinding, Lumen::FRenderError>
Lumen::FRenderGraphContext::GetResourceBinding ( const FRenderResourceHandle InResource ) const noexcept
{
    /**
     * INFO: Validate the resource handle and return its binding.
     */

    LUMEN_EXPECT( Resource, Graph.GetResource( InResource ) );
    return Bindings.at( InResource.Index );
}

/* */

Lumen::TExpected<Lumen::RHI::FRHITransition, Lumen::FRenderError>
Lumen::FRenderGraphContext::ResolveTransition ( const USize InTransitionIndex ) const noexcept
{
    /**
     * INFO: Check that the transition index is in range.
     */

    if ( InTransitionIndex >= Graph.GetTransitions().size() ) [[unlikely]]
    {
        return MakeUnexpected<FRenderError>( FRenderError{ .Code = ERenderErrorCode::TransitionOutOfRange } );
    }

    /**
     * INFO: Retrieve the declared transition, its resource, and the associated binding.
     */

    const FRenderTransition &Transition = Graph.GetTransitions().at( InTransitionIndex );
    LUMEN_EXPECT( Resource, Graph.GetResource( Transition.Resource ) );

    const FRenderResourceBinding &Binding = Bindings.at( Transition.Resource.Index );

    /**
     * INFO: Materialize the RHI transition from the declared transition and the bound resource.
     */

    TExpected<RHI::FRHITransition, FRenderError> RHITransition =
        MakeBoundTransition( Transition.Resource, Resource->Desc, Binding, Transition.Range, Transition.Before, Transition.After,
                             Transition.SourceQueue, Transition.DestinationQueue, ERenderErrorCode::InvalidTransition );

    /**
     * INFO: Propagate any error raised while materializing the transition.
     */

    if ( not RHITransition ) [[unlikely]]
    {
        return MakeUnexpected( std::move( RHITransition ).Error() );
    }

    return std::move( *RHITransition );
}
