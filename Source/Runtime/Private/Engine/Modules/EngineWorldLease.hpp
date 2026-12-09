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

    namespace Internal
    {

        /**
         * @struct FWorldLease
         * @brief Holds a world instance, its ingress journal and its atomic logical-closure state.
         */
        struct FWorldLease
        {
            explicit FWorldLease ( const FWorldDesc &InDesc ) noexcept;

            void RequestClose () noexcept;
            [[nodiscard]] Bool IsCloseRequested () const noexcept;

            FWorld World;
            FWorldIngressJournal Journal;
            UInt64 LastCompletedFrame = 0ULL;
            TAtomic<Bool> bCloseRequested{ false };

            /** INFO: Last failure signatures already logged by the world module; reset on recovery where detectable. */
            TOptional<EWorldTickError> LastLoggedTickError;
            TOptional<FRenderSnapshotError> LastLoggedRenderError;
            TOptional<EReplicationError> LastLoggedReplicationError;
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
