/**
 * @file RHIMemoryReservation.hpp
 * @brief Declares the share of a memory budget that one live resource holds.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>
#include <Core/NonMovable.hpp>
#include <Memory/SharedPtr.hpp>
#include <RHI/Memory/RHIMemoryBudget.hpp>
#include <RHI/Memory/RHIMemoryClass.hpp>
#include <RHIExport.hpp>

namespace Lumen
{

namespace RHI
{

    /**
     * @class FRHIMemoryReservation
     * @brief Device-local bytes of one live resource, given back to their budget on destruction.
     * @details The other memory classes belong to the system and are not counted.
     */
    class RHI_EXPORT FRHIMemoryReservation final : public FNonCopyable, public FNonMovable
    {
    public:

        /** @param InBudget Budget of the device; nothing is counted without one. */
        FRHIMemoryReservation ( TSharedPtr<FRHIMemoryBudget> InBudget, ERHIMemoryClass InMemoryClass, UInt64 InSize ) noexcept;
        ~FRHIMemoryReservation () noexcept;

    private:

        TSharedPtr<FRHIMemoryBudget> Budget;
        UInt64 Size = 0ULL;
    };

} // namespace RHI

} // namespace Lumen
