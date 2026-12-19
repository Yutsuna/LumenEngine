/**
 * @file CapturingShaderHost.cpp
 * @brief Implements the fake feature host recording assembler descriptions.
 */

#include "CapturingShaderHost.hpp"

#include <Memory/SharedPtr.hpp>

namespace Lumen
{

/**
 * Public
 */

const FRenderHostCapabilities &FCapturingShaderHost::GetCapabilities () const noexcept
{
    return Capabilities;
}

/* */

TRenderExtensionExpected<FRenderShaderRef> FCapturingShaderHost::CreateShader ( const FRenderShaderDesc &InDesc ) noexcept
{
    static_cast<void>( InDesc );
    ++ShaderCount;
    return MakeShared<IRenderOpaqueObject>();
}

/* */

TRenderExtensionExpected<FRenderSamplerRef> FCapturingShaderHost::CreateSampler ( const FRenderSamplerDesc &InDesc ) noexcept
{
    static_cast<void>( InDesc );
    return MakeShared<IRenderOpaqueObject>();
}

/* */

TRenderExtensionExpected<FRenderBindingLayoutRef>
FCapturingShaderHost::CreateBindingLayout ( const FRenderBindingLayoutDesc &InDesc ) noexcept
{
    LastBindingLayoutDesc = InDesc;
    return MakeShared<IRenderOpaqueObject>();
}

/* */

TRenderExtensionExpected<FRenderPipelineLayoutRef>
FCapturingShaderHost::CreatePipelineLayout ( const FRenderPipelineLayoutDesc &InDesc ) noexcept
{
    LastPipelineLayoutDesc = InDesc;
    return MakeShared<IRenderOpaqueObject>();
}

/* */

TRenderExtensionExpected<FRenderPipelineRef>
FCapturingShaderHost::CreateGraphicsPipeline ( const FRenderGraphicsPipelineDesc &InDesc ) noexcept
{
    static_cast<void>( InDesc );
    ++PipelineCount;
    return MakeShared<IRenderOpaqueObject>();
}

/* */

TRenderExtensionExpected<FRenderTextureRef> FCapturingShaderHost::CreateTexture ( const FRenderTextureDesc &InDesc ) noexcept
{
    static_cast<void>( InDesc );
    return MakeShared<IRenderOpaqueObject>();
}

/* */

TRenderExtensionExpected<FRenderBufferRef> FCapturingShaderHost::CreateBuffer ( const FRenderBufferDesc &InDesc ) noexcept
{
    static_cast<void>( InDesc );
    return MakeShared<IRenderOpaqueObject>();
}

/* */

FRenderExtensionExpected FCapturingShaderHost::WriteBuffer ( const FRenderBufferRef &InBuffer,
                                                             const USize InOffset,
                                                             const TSpan<const Byte> InBytes ) noexcept
{
    static_cast<void>( InBuffer );
    static_cast<void>( InOffset );
    static_cast<void>( InBytes );
    return {};
}

/* */

FRenderExtensionExpected FCapturingShaderHost::WriteTexture ( const FRenderTextureRef &InTexture,
                                                              const TSpan<const Byte> InTexels ) noexcept
{
    static_cast<void>( InTexture );
    static_cast<void>( InTexels );
    return {};
}

/* */

TRenderExtensionExpected<FRenderTextureViewRef>
FCapturingShaderHost::CreateTextureView ( const FRenderTextureRef &InTexture ) noexcept
{
    static_cast<void>( InTexture );
    return MakeShared<IRenderOpaqueObject>();
}

/* */

TRenderExtensionExpected<FRenderBindingSetRef>
FCapturingShaderHost::CreateBindingSet ( const FRenderBindingLayoutRef &InLayout ) noexcept
{
    static_cast<void>( InLayout );
    ++BindingSetCount;
    return MakeShared<IRenderOpaqueObject>();
}

/* */

FRenderExtensionExpected FCapturingShaderHost::WriteBindingSet ( const FRenderBindingSetRef &InSet,
                                                                 TSpan<const FRenderBindingWrite> InWrites ) noexcept
{
    static_cast<void>( InSet );
    static_cast<void>( InWrites );
    return {};
}

/* */

TUniquePtr<IRenderFrameBuilder> FCapturingShaderHost::CreateFrameBuilder ( const FRenderFrameCapacities &InCapacities ) noexcept
{
    static_cast<void>( InCapacities );
    return {};
}

} // namespace Lumen
