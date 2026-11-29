/**
 * @file IngressResult.hpp
 * @brief Shared helper for reporting rejected camera ingress publications.
 */

#pragma once

#include <Templates/Expected.hpp>
#include <World/WorldIngressJournal.hpp>

namespace Lumen
{
namespace Internal
{

/**
 * @brief Logs a camera publication rejected by the ingress journal.
 * @param InResult Result returned by FOrbitController.
 */
inline void LogIngressResult ( const TExpected<void, EWorldIngressError> &InResult ) noexcept;

} // namespace Internal
} // namespace Lumen

#include "Inline/IngressResult.inl"
