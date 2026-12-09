/**
 * @file RHIVertexLayout.cpp
 * @brief Implements vertex layout validation and hashing.
 */

#include <RHI/Pipelines/RHIVertexLayout.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>
Lumen::RHI::FRHIExpected Lumen::RHI::FRHIVertexLayout::Validate () const noexcept
{
    for ( USize First = 0U; First < Attributes.size(); ++First )
    {
        if ( Attributes[First].Format == ERHIFormat::Unknown or Attributes[First].Format >= ERHIFormat::Count )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidPipeline( "Unknown vertex format" ) );
        }
        const UInt32 BufferSlot = Attributes[First].BufferSlot;
        const Bool bHasBuffer   = Algo::AnyOf( Buffers, [BufferSlot] ( const auto &InBuffer ) noexcept -> Bool
        {
            return InBuffer.Slot == BufferSlot;
        } );
        if ( not bHasBuffer )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidPipeline( "Vertex attribute has no buffer" ) );
        }
        for ( USize Second = First + 1U; Second < Attributes.size(); ++Second )
        {
            if ( Attributes[First].Location == Attributes[Second].Location )
            {
                return MakeUnexpected<FRHIError>( MakeRHIInvalidPipeline( "Duplicate vertex location" ) );
            }
        }
    }
    for ( USize First = 0U; First < Buffers.size(); ++First )
    {
        if ( Buffers[First].Stride == 0U )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidPipeline( "Vertex buffer stride is zero" ) );
        }
        for ( USize Second = First + 1U; Second < Buffers.size(); ++Second )
        {
            if ( Buffers[First].Slot == Buffers[Second].Slot )
            {
                return MakeUnexpected<FRHIError>( MakeRHIInvalidPipeline( "Duplicate vertex buffer slot" ) );
            }
        }
    }
    return {};
}
Lumen::UInt64 Lumen::RHI::FRHIVertexLayout::GetHash () const noexcept
{
    /** NOTE: Hash declared fields only; struct padding is indeterminate and must not affect identity. */
    UInt64 Hash = 0ULL;
    Algo::ForEach( Buffers, [&Hash] ( const auto &Buffer ) noexcept
    {
        Hash = RHIHashCombine( Hash, RHIHashValue( Buffer.Slot ) );
        Hash = RHIHashCombine( Hash, RHIHashValue( Buffer.Stride ) );
        Hash = RHIHashCombine( Hash, RHIHashValue( Buffer.Rate ) );
    } );
    Algo::ForEach( Attributes, [&Hash] ( const auto &Attribute ) noexcept
    {
        Hash = RHIHashCombine( Hash, RHIHashValue( Attribute.Location ) );
        Hash = RHIHashCombine( Hash, RHIHashValue( Attribute.BufferSlot ) );
        Hash = RHIHashCombine( Hash, RHIHashValue( Attribute.Format ) );
        Hash = RHIHashCombine( Hash, RHIHashValue( Attribute.Offset ) );
    } );
    return Hash;
}
