/**
 * @file RHIPipelineCacheKey.cpp
 * @brief Implements canonical pipeline and shader cache hashing.
 */

#include <RHI/Pipelines/RHIPipelineCacheKey.hpp>

#include <Algo/ForEach.hpp>

namespace
{

template <typename ValueType> void HashField ( Lumen::UInt64 &InOutHash, const ValueType &InValue ) noexcept
{
    InOutHash = Lumen::RHI::RHIHashCombine( InOutHash, Lumen::RHI::RHIHashValue( InValue ) );
}

struct FLayoutHashes
{
    Lumen::UInt64 FullHash    = 0ULL;
    Lumen::UInt64 BindingHash = 0ULL;
};

FLayoutHashes ComputeLayoutHashes ( const Lumen::RHI::IRHIPipelineLayout *InLayout ) noexcept
{
    using namespace Lumen;
    using namespace Lumen::RHI;
    FLayoutHashes Hashes;
    if ( InLayout == nullptr )
    {
        return Hashes;
    }
    const FRHIPipelineLayoutDesc &Desc = InLayout->GetDesc();
    HashField( Hashes.FullHash, static_cast<UInt64>( Desc.BindingLayouts.size() ) );
    Algo::ForEach( Desc.BindingLayouts, [&Hashes] ( const TSharedRef<IRHIBindingLayout> &Layout ) noexcept
    {
        const UInt64 LayoutHash = Layout->GetDesc().GetHash();
        HashField( Hashes.FullHash, LayoutHash );
        Hashes.BindingHash = RHIHashCombine( Hashes.BindingHash, LayoutHash );
    } );
    HashField( Hashes.FullHash, static_cast<UInt64>( Desc.InlineConstants.size() ) );
    Algo::ForEach( Desc.InlineConstants, [&Hashes] ( const FRHIInlineConstantRange &Range ) noexcept
    {
        HashField( Hashes.FullHash, Range.Offset );
        HashField( Hashes.FullHash, Range.Size );
        HashField( Hashes.FullHash, Range.Stages );
    } );
    return Hashes;
}

Lumen::UInt64 HashStencil ( Lumen::UInt64 InHash, const Lumen::RHI::FRHIStencilState &InStencil ) noexcept
{
    HashField( InHash, InStencil.FailOp );
    HashField( InHash, InStencil.DepthFailOp );
    HashField( InHash, InStencil.PassOp );
    HashField( InHash, InStencil.Compare );
    return InHash;
}

Lumen::UInt64 HashGraphicsState ( const Lumen::RHI::FRHIGraphicsPipelineDesc &InDesc,
                                  const Lumen::UInt64 InLayoutHash,
                                  const Lumen::UInt64 InVertexLayoutHash ) noexcept
{
    using namespace Lumen;
    using namespace Lumen::RHI;
    UInt64 Hash = InLayoutHash;
    HashField( Hash, InVertexLayoutHash );
    HashField( Hash, InDesc.Topology );

    HashField( Hash, static_cast<UInt64>( InDesc.Blend.Attachments.size() ) );
    Algo::ForEach( InDesc.Blend.Attachments, [&Hash] ( const FRHIBlendAttachmentState &Attachment ) noexcept
    {
        HashField( Hash, Attachment.bEnabled );
        HashField( Hash, Attachment.SourceColor );
        HashField( Hash, Attachment.DestinationColor );
        HashField( Hash, Attachment.ColorOp );
        HashField( Hash, Attachment.SourceAlpha );
        HashField( Hash, Attachment.DestinationAlpha );
        HashField( Hash, Attachment.AlphaOp );
        HashField( Hash, Attachment.WriteMask );
    } );

    HashField( Hash, InDesc.DepthStencil.bDepthTest );
    HashField( Hash, InDesc.DepthStencil.bDepthWrite );
    HashField( Hash, InDesc.DepthStencil.bStencilTest );
    HashField( Hash, InDesc.DepthStencil.DepthCompare );
    Hash = HashStencil( Hash, InDesc.DepthStencil.Front );
    Hash = HashStencil( Hash, InDesc.DepthStencil.Back );

    HashField( Hash, InDesc.Rasterizer.Fill );
    HashField( Hash, InDesc.Rasterizer.Cull );
    HashField( Hash, InDesc.Rasterizer.FrontFace );
    HashField( Hash, InDesc.Rasterizer.bDepthClip );
    HashField( Hash, InDesc.Rasterizer.DepthBiasConstant );
    HashField( Hash, InDesc.Rasterizer.DepthBiasSlope );

    HashField( Hash, InDesc.Multisample.Count );
    HashField( Hash, InDesc.Multisample.SampleMask );
    HashField( Hash, InDesc.Multisample.bAlphaToCoverage );
    HashField( Hash, InDesc.DynamicStates );
    HashField( Hash, static_cast<UInt64>( InDesc.ColorFormats.size() ) );
    Algo::ForEach( InDesc.ColorFormats, [&Hash] ( const ERHIFormat Format ) noexcept
    {
        HashField( Hash, Format );
    } );
    HashField( Hash, InDesc.DepthStencilFormat );
    return Hash;
}

Lumen::RHI::FRHIPipelineCompatibility MakeCompatibility ( const Lumen::UInt64 InBindingLayoutHash ) noexcept
{
    Lumen::RHI::FRHIPipelineCompatibility Compatibility;
    Compatibility.LayoutHash = InBindingLayoutHash;
    return Compatibility;
}

} // namespace

Lumen::UInt64 Lumen::RHI::FRHIPipelineCacheKey::GetHash () const noexcept
{
    UInt64 Hash = Compatibility.GetHash();
    HashField( Hash, StateHash );
    HashField( Hash, static_cast<UInt64>( ShaderHashes.size() ) );
    Algo::ForEach( ShaderHashes, [&Hash] ( const UInt64 ShaderHash ) noexcept
    {
        HashField( Hash, ShaderHash );
    } );
    HashField( Hash, BackendCacheSchemaVersion );
    return Hash;
}

Lumen::UInt64 Lumen::RHI::GetRHIShaderCacheHash ( const IRHIShader &InShader ) noexcept
{
    const FRHIShaderDesc &Desc = InShader.GetDesc();
    UInt64 Hash                = RHIHashBytes( Desc.Bytecode );
    HashField( Hash, Desc.Stage );
    HashField( Hash, Desc.Format );
    const Byte *EntryPointBytes = reinterpret_cast<const Byte *>( Desc.EntryPoint.data() );
    HashField( Hash, RHIHashBytes( TSpan<const Byte>( EntryPointBytes, Desc.EntryPoint.size() ) ) );
    HashField( Hash, static_cast<UInt64>( Desc.Reflection.Bindings.size() ) );
    Algo::ForEach( Desc.Reflection.Bindings, [&Hash] ( const FRHIShaderBindingReflection &Binding ) noexcept
    {
        HashField( Hash, Binding.Slot );
        HashField( Hash, Binding.Kind );
        HashField( Hash, Binding.Count );
        HashField( Hash, Binding.Stages );
    } );
    Algo::ForEach( Desc.Reflection.WorkgroupSize, [&Hash] ( const UInt32 Size ) noexcept
    {
        HashField( Hash, Size );
    } );
    HashField( Hash, Desc.Reflection.InlineConstantBytes );
    return Hash;
}

Lumen::RHI::FRHIPipelineCacheKey Lumen::RHI::MakeRHIGraphicsPipelineCacheKey ( const FRHIGraphicsPipelineDesc &InDesc,
                                                                               const UInt64 InBackendCacheSchemaVersion ) noexcept
{
    const FLayoutHashes LayoutHashes = ComputeLayoutHashes( InDesc.Layout.Get() );
    const UInt64 VertexLayoutHash    = InDesc.VertexLayout.GetHash();
    FRHIPipelineCacheKey Key;
    Key.Compatibility                    = MakeCompatibility( LayoutHashes.BindingHash );
    Key.Compatibility.ColorFormats       = InDesc.ColorFormats;
    Key.Compatibility.DepthStencilFormat = InDesc.DepthStencilFormat;
    Key.Compatibility.SampleCount        = InDesc.Multisample.Count;
    Key.Compatibility.VertexLayoutHash   = VertexLayoutHash;
    Key.StateHash                        = HashGraphicsState( InDesc, LayoutHashes.FullHash, VertexLayoutHash );
    Key.BackendCacheSchemaVersion        = InBackendCacheSchemaVersion;
    if ( InDesc.VertexShader )
    {
        Key.ShaderHashes.push_back( GetRHIShaderCacheHash( *InDesc.VertexShader ) );
    }
    if ( InDesc.PixelShader )
    {
        Key.ShaderHashes.push_back( GetRHIShaderCacheHash( *InDesc.PixelShader ) );
    }
    return Key;
}

Lumen::RHI::FRHIPipelineCacheKey Lumen::RHI::MakeRHIComputePipelineCacheKey ( const FRHIComputePipelineDesc &InDesc,
                                                                              const UInt64 InBackendCacheSchemaVersion ) noexcept
{
    const FLayoutHashes LayoutHashes = ComputeLayoutHashes( InDesc.Layout.Get() );
    FRHIPipelineCacheKey Key;
    Key.Compatibility             = MakeCompatibility( LayoutHashes.BindingHash );
    Key.StateHash                 = LayoutHashes.FullHash;
    Key.BackendCacheSchemaVersion = InBackendCacheSchemaVersion;
    if ( InDesc.Shader )
    {
        Key.ShaderHashes.push_back( GetRHIShaderCacheHash( *InDesc.Shader ) );
    }
    return Key;
}
