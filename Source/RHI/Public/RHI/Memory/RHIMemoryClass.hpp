/**
 * @file RHIMemoryClass.hpp
 * @brief Defines portable memory classes.
 */
#pragma once

#include <Core/CoreTypes.hpp>

namespace Lumen
{

namespace RHI
{

    /**
     * @enum ERHIMemoryClass
     * @brief Device, upload, and readback memory categories.
     */
    enum class ERHIMemoryClass : UInt8
    {
        DeviceLocal,
        Upload,
        Readback,
    };

    /** @return True when CPU mapping is defined for this class. */
    [[nodiscard]] constexpr Bool IsRHICpuAccessible ( const ERHIMemoryClass InClass ) noexcept;

} // namespace RHI

} // namespace Lumen

#include "Inline/RHIMemoryClass.inl"
