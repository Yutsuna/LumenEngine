/**
 * @file RHIHeapDesc.hpp
 * @brief Defines native heap creation parameters.
 */

#pragma once

#include <RHI/Memory/RHIMemoryClass.hpp>
#include <RHI/Types/RHIError.hpp>
#include <RHIExport.hpp>

namespace Lumen
{

namespace RHI
{

    /**
     * @struct FRHIHeapDesc
     * @brief Size and memory class of a heap.
     */
    struct RHI_EXPORT FRHIHeapDesc
    {
        UInt64 Size                 = 0ULL;
        ERHIMemoryClass MemoryClass = ERHIMemoryClass::DeviceLocal;

        /** @return Success for a nonzero heap size. */
        [[nodiscard]] FRHIExpected Validate () const noexcept;
    };

} // namespace RHI

} // namespace Lumen
