/**
 * @file RHICopyFootprint.cpp
 * @brief Implements overflow-safe linear copy footprint calculation.
 */

#include <RHI/Types/RHICopyFootprint.hpp>
#include <RHI/Types/RHIFormatInfo.hpp>
#include <RHI/Utilities/RHIAlignment.hpp>
#include <RHI/Utilities/RHICheckedMath.hpp>

/**
 * Public
 */

Lumen::TExpected<Lumen::RHI::FRHICopyFootprint, Lumen::RHI::FRHIError> Lumen::RHI::ComputeRHICopyFootprint (
    const ERHIFormat InFormat, const FRHIExtent3D InExtent, const UInt64 InOffset, const UInt64 InRowAlignment ) noexcept
{
    const TOptional<FRHIFormatInfo> Info = TryGetRHIFormatInfo( InFormat );
    if ( not Info or InFormat == ERHIFormat::Unknown or not InExtent.IsValid() or not RHIIsPowerOfTwo( InRowAlignment ) )
    {
        return MakeUnexpected( MakeRHIInvalidArgument( ERHIErrorCondition::Resource,
                                                       "Copy footprint requires a known format, extent, and valid alignment" ) );
    }

    LUMEN_OPTIONAL_AS( BlocksX, RHICheckedDivideCeil( InExtent.Width, static_cast<UInt32>( Info->BlockWidth ) ),
                       MakeRHIInvalidResource( "Copy block count overflow" ) );
    LUMEN_OPTIONAL_AS( BlocksY, RHICheckedDivideCeil( InExtent.Height, static_cast<UInt32>( Info->BlockHeight ) ),
                       MakeRHIInvalidResource( "Copy block count overflow" ) );
    LUMEN_OPTIONAL_AS( TightPitch,
                       RHICheckedMultiply( static_cast<UInt64>( BlocksX ), static_cast<UInt64>( Info->BytesPerBlock ) ),
                       MakeRHIInvalidResource( "Copy row pitch overflow" ) );
    LUMEN_OPTIONAL_AS( RowPitch, RHIAlignUp( TightPitch, InRowAlignment ),
                       MakeRHIInvalidResource( "Copy footprint size overflow" ) );
    LUMEN_OPTIONAL_AS( SlicePitch, RHICheckedMultiply( RowPitch, static_cast<UInt64>( BlocksY ) ),
                       MakeRHIInvalidResource( "Copy footprint size overflow" ) );
    LUMEN_OPTIONAL_AS( TotalSize, RHICheckedMultiply( SlicePitch, static_cast<UInt64>( InExtent.Depth ) ),
                       MakeRHIInvalidResource( "Copy footprint size overflow" ) );

    return FRHICopyFootprint{
        .Offset     = InOffset,
        .RowPitch   = RowPitch,
        .SlicePitch = SlicePitch,
        .TotalSize  = TotalSize,
        .RowCount   = BlocksY,
        .SliceCount = InExtent.Depth,
    };
}
