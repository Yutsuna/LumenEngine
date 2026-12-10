/**
 * @file WorldServiceTestAccess.hpp
 * @brief Internal inspection hooks for Runtime tests and benchmarks.
 */

#pragma once

#include <Engine/Modules/EngineWorldLease.hpp>
#include <Services/WorldService.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        class FWorldServiceTestAccess final
        {
        public:

            [[nodiscard]] static FWorld *GetWorld ( const FWorldHandle &InHandle ) noexcept;
            [[nodiscard]] static FWorld *GetWorld ( const FWorldOwner &InOwner ) noexcept;
            [[nodiscard]] static FWorldIngressJournal *GetJournal ( const FWorldHandle &InHandle ) noexcept;
            [[nodiscard]] static FWorldIngressJournal *GetJournal ( const FWorldOwner &InOwner ) noexcept;
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

#include "Inline/WorldServiceTestAccess.inl"
