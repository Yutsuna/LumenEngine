/**
 * @file OrbitService.inl
 * @brief Inline identities of the orbit service: weak-ref conversion and the id hash.
 */

#pragma once

#include <Services/OrbitService.hpp>

/**
 * INFO: Inline because ordering clients (the game) build refs from handles across the DLL
 *       boundary; the conversion is a plain id copy through the exported handle API.
 */
inline Lumen::FOrbitRef::FOrbitRef ( const FOrbitHandle &InHandle ) noexcept : Id( InHandle.GetId() )
{
    /* */
}

/* */

inline Lumen::USize std::hash<Lumen::FOrbitId>::operator()( const Lumen::FOrbitId &InId ) const noexcept
{
    /**
     * INFO: Multiplicative mix: monotonic ids would otherwise cluster in bucket order.
     */
    return static_cast<Lumen::USize>( InId.GetValue() * 0x9E3779B97F4A7C15ULL );
}
