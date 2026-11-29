/**
 * @file IngressResult.inl
 * @brief Implements the shared ingress result logging helper.
 */

#pragma once

#include <Subscribers/IngressResult.hpp>

#include <LogLumina.hpp>

namespace Lumen
{
namespace Internal
{

inline void LogIngressResult ( const TExpected<void, EWorldIngressError> &InResult ) noexcept
{
    if ( not InResult )
    {
        LUMEN_LOG_WARNING( LogLumina, "Lumina camera message was rejected: journal error {}.",
                           static_cast<UInt32>( InResult.Error() ) );
    }
}

} // namespace Internal
} // namespace Lumen
