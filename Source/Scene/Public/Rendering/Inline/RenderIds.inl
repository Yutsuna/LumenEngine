/**
 * @file RenderIds.inl
 * @brief Inline implementation of rendering identifiers.
 */

#pragma once

#include <Rendering/RenderIds.hpp>

constexpr Lumen::FRenderProxyId::FRenderProxyId ( const UInt64 InValue ) noexcept : Value( InValue )
{
    /** Empty */
}

constexpr Lumen::Bool Lumen::FRenderProxyId::IsValid () const noexcept
{
    return Value != 0ULL;
}

constexpr Lumen::UInt64 Lumen::FRenderProxyId::GetValue () const noexcept
{
    return Value;
}

constexpr Lumen::FRenderGeometryId::FRenderGeometryId ( const UInt64 InValue ) noexcept : Value( InValue )
{
    /** Empty */
}

constexpr Lumen::Bool Lumen::FRenderGeometryId::IsValid () const noexcept
{
    return Value != 0ULL;
}

constexpr Lumen::UInt64 Lumen::FRenderGeometryId::GetValue () const noexcept
{
    return Value;
}

constexpr Lumen::FRenderMaterialId::FRenderMaterialId ( const UInt64 InValue ) noexcept : Value( InValue )
{
    /** Empty */
}

constexpr Lumen::Bool Lumen::FRenderMaterialId::IsValid () const noexcept
{
    return Value != 0ULL;
}

constexpr Lumen::UInt64 Lumen::FRenderMaterialId::GetValue () const noexcept
{
    return Value;
}
