/**
 * @file RHICopyFootprint.cpp
 * @brief Implements overflow-safe linear copy footprint calculation.
 */

#include <RHI/Types/RHICopyFootprint.hpp>
#include <RHI/Types/RHIFormatInfo.hpp>
#include <RHI/Utilities/RHIAlignment.hpp>
#include <RHI/Utilities/RHICheckedMath.hpp>

Lumen::TExpected<Lumen::RHI::FRHICopyFootprint, Lumen::RHI::FRHIError> Lumen::RHI::ComputeRHICopyFootprint (
    const ERHIFormat InFormat, const FRHIExtent3D InExtent, const UInt64 InOffset, const UInt64 InRowAlignment ) noexcept
{
    const TOptional<FRHIFormatInfo> Info = TryGetRHIFormatInfo( InFormat );
    if ( not Info or InFormat == ERHIFormat::Unknown or not InExtent.IsValid() or not RHIIsPowerOfTwo( InRowAlignment ) )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidArgument(
            ERHIErrorCondition::Resource, "Copy footprint requires a known format, extent, and valid alignment" ) );
    }

    const TOptional<UInt32> BlocksX = RHICheckedDivideCeil( InExtent.Width, static_cast<UInt32>( Info->BlockWidth ) );
    const TOptional<UInt32> BlocksY = RHICheckedDivideCeil( InExtent.Height, static_cast<UInt32>( Info->BlockHeight ) );
    if ( not BlocksX or not BlocksY )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidResource( "Copy block count overflow" ) );
    }

    const TOptional<UInt64> TightPitch =
        RHICheckedMultiply( static_cast<UInt64>( *BlocksX ), static_cast<UInt64>( Info->BytesPerBlock ) );
    if ( not TightPitch )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidResource( "Copy row pitch overflow" ) );
    }
    const TOptional<UInt64> RowPitch = RHIAlignUp( *TightPitch, InRowAlignment );
    if ( not RowPitch )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidResource( "Copy footprint size overflow" ) );
    }
    const TOptional<UInt64> SlicePitch = RHICheckedMultiply( *RowPitch, static_cast<UInt64>( *BlocksY ) );
    if ( not SlicePitch )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidResource( "Copy footprint size overflow" ) );
    }
    const TOptional<UInt64> TotalSize = RHICheckedMultiply( *SlicePitch, static_cast<UInt64>( InExtent.Depth ) );
    if ( not TotalSize )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidResource( "Copy footprint size overflow" ) );
    }

    return FRHICopyFootprint{
        .Offset     = InOffset,
        .RowPitch   = *RowPitch,
        .SlicePitch = *SlicePitch,
        .TotalSize  = *TotalSize,
        .RowCount   = *BlocksY,
        .SliceCount = InExtent.Depth,
    };
}
