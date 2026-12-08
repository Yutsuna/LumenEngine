/**
 * @file EngineWorldLease.hpp
 * @brief Private shared world storage used by World and Renderer providers.
 */

#pragma once

#include <World/World.hpp>

namespace Lumen
{

namespace Runtime
{

    class FEngineWorldModule;

    namespace Internal
    {

        /**
         * @struct FWorldLease
         * @brief Holds a world instance and its ingress journal.
         */
        struct FWorldLease
        {
            explicit FWorldLease ( const FWorldDesc &InDesc ) noexcept;

            FWorld World;
            FWorldIngressJournal Journal;
            FEngineWorldModule *Owner = nullptr;
            UInt64 LastCompletedFrame = 0ULL;

            /** INFO: Last failure signatures already logged by the world module; reset on recovery where detectable. */
            TOptional<EWorldTickError> LastLoggedTickError;
            TOptional<FRenderSnapshotError> LastLoggedRenderError;
            TOptional<EReplicationError> LastLoggedReplicationError;
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
