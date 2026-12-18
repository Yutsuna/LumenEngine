/**
 * @file RenderFeatureHost.inl
 * @brief Inline and template implementations of the private feature objects.
 */

#pragma once

#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <utility>

/**
 * Public
 */

/* */

inline Lumen::FRenderTextureObject::FRenderTextureObject ( TSharedRef<RHI::IRHITexture> InTexture,
                                                           RHI::ERHIResourceState InState ) noexcept
    : Texture( std::move( InTexture ) ), CommittedState( InState )
{
    /* */
}

/* */

inline Lumen::FRenderTextureViewObject::FRenderTextureViewObject ( TSharedRef<RHI::IRHITextureView> InView,
                                                                   TSharedPtr<FRenderTextureObject> InTexture ) noexcept
    : View( std::move( InView ) ), Texture( std::move( InTexture ) )
{
    /* */
}

/* */

inline Lumen::FRenderBufferObject::FRenderBufferObject ( TSharedRef<RHI::IRHIBuffer> InBuffer ) noexcept
    : Buffer( std::move( InBuffer ) )
{
    /* */
}

/* */

inline Lumen::FRenderShaderObject::FRenderShaderObject ( TSharedRef<RHI::IRHIShader> InShader ) noexcept
    : Shader( std::move( InShader ) )
{
    /* */
}

/* */

inline Lumen::FRenderSamplerObject::FRenderSamplerObject ( TSharedRef<RHI::IRHISampler> InSampler ) noexcept
    : Sampler( std::move( InSampler ) )
{
    /* */
}

/* */

inline Lumen::FRenderBindingLayoutObject::FRenderBindingLayoutObject ( TSharedRef<RHI::IRHIBindingLayout> InLayout ) noexcept
    : Layout( std::move( InLayout ) )
{
    /* */
}

/* */

inline Lumen::FRenderPipelineLayoutObject::FRenderPipelineLayoutObject ( TSharedRef<RHI::IRHIPipelineLayout> InLayout ) noexcept
    : Layout( std::move( InLayout ) )
{
    /* */
}

/* */

inline Lumen::FRenderPipelineObject::FRenderPipelineObject ( TSharedRef<RHI::IRHIPipeline> InPipeline,
                                                             const USize InBindingLayoutCount ) noexcept
    : Pipeline( std::move( InPipeline ) ), BindingLayoutCount( InBindingLayoutCount )
{
    /* */
}

/* */

inline Lumen::FRenderBindingSetObject::FRenderBindingSetObject ( TSharedRef<RHI::IRHIBindingSet> InSet ) noexcept
    : Set( std::move( InSet ) )
{
    /* */
}

/* */

inline Lumen::FRenderPendingState::FRenderPendingState ( TSharedPtr<FRenderTextureObject> InTexture,
                                                         RHI::ERHIResourceState InState ) noexcept
    : Texture( std::move( InTexture ) ), State( InState )
{
    /* */
}

/* */

inline Lumen::RHI::IRHIDevice &Lumen::FRenderFeatureHost::GetDevice () const noexcept
{
    return *Device;
}

/* */

template <typename TType> TType *Lumen::AsOpaque ( const Lumen::TSharedPtr<Lumen::IRenderOpaqueObject> &InRef ) noexcept
{
    return InRef.IsValid() ? dynamic_cast<TType *>( InRef.Get() ) : nullptr;
}
