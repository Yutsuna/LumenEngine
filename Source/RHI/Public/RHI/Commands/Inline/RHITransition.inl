/**
 * @file RHITransition.inl
 * @brief Implements transition dispatch to the matching callback.
 */

#pragma once

#include <RHI/Commands/RHITransition.hpp>

#include <variant>

/**
 * Public
 */

template <typename TBufferFn, typename TTextureFn>
Lumen::Bool
Lumen::RHI::VisitTransition ( const FRHITransition &InTransition, TBufferFn &&InBufferFn, TTextureFn &&InTextureFn ) noexcept
{
    if ( const FRHIBufferTransition *Buffer = std::get_if<FRHIBufferTransition>( &InTransition ) )
    {
        InBufferFn( *Buffer );
        return true;
    }
    if ( const FRHITextureTransition *Texture = std::get_if<FRHITextureTransition>( &InTransition ) )
    {
        InTextureFn( *Texture );
        return true;
    }
    return false;
}
