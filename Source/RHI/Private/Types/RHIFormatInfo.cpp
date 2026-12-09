/**
 * @file RHIFormatInfo.cpp
 * @brief Implements safe format-table lookup.
 */

#include "RHIFormatTable.hpp"

/**
 * Private
 */

namespace
{

[[nodiscard]] const Lumen::RHI::FRHIFormatInfo *FindRHIFormatInfo ( const Lumen::RHI::ERHIFormat InFormat ) noexcept
{
    const Lumen::TSpan<const Lumen::RHI::FRHIFormatInfo> Table = Lumen::RHI::GetRHIFormatTable();
    const Lumen::USize Index                                   = static_cast<Lumen::USize>( InFormat );
    return Index < Table.size() ? &Table[Index] : nullptr;
}

} // namespace

/**
 * Public
 */

const Lumen::RHI::FRHIFormatInfo &Lumen::RHI::GetRHIFormatInfo ( const ERHIFormat InFormat ) noexcept
{
    const FRHIFormatInfo *Info = FindRHIFormatInfo( InFormat );
    return Info ? *Info : GetRHIFormatTable()[0];
}

/* */

Lumen::TOptional<Lumen::RHI::FRHIFormatInfo> Lumen::RHI::TryGetRHIFormatInfo ( const ERHIFormat InFormat ) noexcept
{
    const FRHIFormatInfo *Info = FindRHIFormatInfo( InFormat );
    return Info ? TOptional<FRHIFormatInfo>( *Info ) : TOptional<FRHIFormatInfo>{};
}
