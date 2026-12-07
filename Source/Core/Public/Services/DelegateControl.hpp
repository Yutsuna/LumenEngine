/**
 * @file DelegateControl.hpp
 * @brief Shared connection endpoint between a multicast delegate and its subscriptions.
 */

#pragma once

#include <Core/CoreTypes.hpp>

namespace Lumen
{

namespace Internal
{

    /**
     * @struct FDelegateControl
     * @brief Shared connection endpoint; it never owns the emitting delegate.
     */
    struct FDelegateControl
    {
        void *Owner                                     = nullptr;
        void ( *Disconnect )( void *, UInt64 ) noexcept = nullptr;
    };

} // namespace Internal

} // namespace Lumen
