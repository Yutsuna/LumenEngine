/**
 * @file RHIDeviceStatus.hpp
 * @brief Defines device lifetime and loss states.
 */

#pragma once

#include <Core/CoreTypes.hpp>

namespace Lumen
{

namespace RHI
{

    /**
     * @enum ERHIDeviceStatus
     * @brief Operational state shared by device and child objects.
     */
    enum class ERHIDeviceStatus : UInt8
    {
        Ready,
        Lost,
        Closed,
    };

} // namespace RHI

} // namespace Lumen
