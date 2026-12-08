/**
 * @file IRHIAllocationObserver.hpp
 * @brief Declares allocation lifecycle notifications and their shared registry.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <RHI/Memory/RHIAllocation.hpp>
#include <Templates/Vector.hpp>

#include <Algo/Any.hpp>

namespace Lumen
{

namespace RHI
{

    /**
     * @class IRHIAllocationObserver
     * @brief Observer used by accounting, diagnostics, and defragmentation.
     */
    class IRHIAllocationObserver
    {
    public:

        virtual ~IRHIAllocationObserver () noexcept = default;

    public:

        /** @brief Called after a successful allocation. */
        virtual void OnAllocationCreated ( const FRHIAllocation &InAllocation ) noexcept = 0;

        /** @brief Called after a successful release. */
        virtual void OnAllocationReleased ( const FRHIAllocation &InAllocation ) noexcept = 0;

        /** @brief Called after a defragmentation move has been executed. */
        virtual void OnAllocationMoved ( const FRHIAllocation &InBefore, const FRHIAllocation &InAfter ) noexcept = 0;
    };

    /**
     * @class FRHIAllocationObserverRegistry
     * @brief Ordered, non-owning collection of allocation lifecycle observers.
     * @details The memory facade registers observers here, and both the facade and the
     *          defragmenter deliver notifications through this registry. Observers must
     *          outlive their registration; notifications arrive in registration order.
     *          The registry is not internally synchronized.
     */
    class FRHIAllocationObserverRegistry final
    {
    public:

        /** @brief Adds an observer unless it is already registered. */
        void Register ( IRHIAllocationObserver &InObserver ) noexcept;

        /** @brief Removes an observer; unknown observers are ignored. */
        void Unregister ( IRHIAllocationObserver &InObserver ) noexcept;

        /** @brief Delivers a creation notification to every registered observer. */
        void NotifyCreated ( const FRHIAllocation &InAllocation ) noexcept;

        /** @brief Delivers a release notification to every registered observer. */
        void NotifyReleased ( const FRHIAllocation &InAllocation ) noexcept;

        /** @brief Delivers a move notification to every registered observer. */
        void NotifyMoved ( const FRHIAllocation &InBefore, const FRHIAllocation &InAfter ) noexcept;

        /** @return Number of currently registered observers. */
        [[nodiscard]] USize GetCount () const noexcept;

        /** @brief Drops every registration; intended for shutdown and test isolation. */
        void Clear () noexcept;

    private:

        TVector<IRHIAllocationObserver *> Observers;
    };

    /**
     * @return Registry shared by the allocation facade and the defragmenter.
     */
    FRHIAllocationObserverRegistry &GetRHIAllocationObserverRegistry () noexcept;

} // namespace RHI

} // namespace Lumen

#include "Inline/IRHIAllocationObserver.inl"
