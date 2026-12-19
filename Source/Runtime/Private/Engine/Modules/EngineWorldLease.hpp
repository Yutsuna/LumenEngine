/**
 * @file EngineWorldLease.hpp
 * @brief Private shared world storage used by World and Renderer providers.
 */

#pragma once

#include <Actors/ActorType.hpp>
#include <Engine/Registry/OwnedRegistry.hpp>
#include <HAL/PlatformMutex.hpp>
#include <Services/RendererAssetHandles.hpp>
#include <Templates/Map.hpp>
#include <Templates/Vector.hpp>
#include <World/World.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FActorTypeCatalog
         * @brief The actor types spawnable by name, shared by the provider and its worlds.
         */
        struct FActorTypeCatalog
        {
            TOwnedRegistry<const FActorType *> Types;
        };

        /**
         * @struct FWorldLease
         * @brief Holds a world instance, its ingress journal and its atomic frame/closure state.
         */
        struct FWorldLease
        {
            FWorldLease ( const FWorldDesc &InDesc, TSharedRef<FActorTypeCatalog> InActorTypes ) noexcept;

            void RequestClose () noexcept;
            [[nodiscard]] Bool IsCloseRequested () const noexcept;

            /**
             * INFO: Replays refused destroys, then drops what is kept for the actors that no longer exist:
             *       mesh handles and guest records (tick-end purge). Takes Mutex; see MeshAttachments below.
             */
            void RetireDeadActors () noexcept;

            /**
             * INFO: Records an actor whose spawn-rollback destroy was refused (partition journal
             *       pressure) so the tick-end purge replays the destroy instead of leaking it.
             */
            void RecordPendingDestroy ( FActorId InActorId ) noexcept;

            /** @brief Destroys every actor InGuest spawned here; a refused destroy is replayed by the tick-end purge. */
            void ReleaseGuest ( FStringView InGuest ) noexcept;

            TSharedRef<FActorTypeCatalog> ActorTypes;

            FWorld World;
            FWorldIngressJournal Journal;

            /**
             * INFO: Copied from FWorldDesc at creation; the provider applies it after a failed tick.
             */
            ETickFailurePolicy TickFailurePolicy = ETickFailurePolicy::RequestExit;

            /**
             * INFO: Guards MeshAttachments and PendingDestroys. Held only for map operations and the
             *       purge; never taken by Scene/world code, so no lock-order cycle exists.
             */
            mutable HAL::FPlatformMutex Mutex;

            /**
             * INFO: Asset leases retained by mesh attachments, keyed by actor. Written by
             *       spawn/attach/detach and the provider tick-end purge under Mutex; the world itself
             *       stores only the POD ids projected into snapshots.
             */
            TMap<FActorId, FMeshAttachment> MeshAttachments;

            /**
             * INFO: Actors spawned through a control obtained with World.Find, keyed by the finding
             *       module. Game thread only, like the controls that write it.
             */
            TMap<FString, TVector<FActorId>> GuestActors;

            /**
             * INFO: The name other modules find this world by and the module that gave it; both empty
             *       while the world is not shared. Game thread only.
             */
            FString SharedName;
            FString SharedBy;

            /**
             * INFO: Actors whose refused rollback destroy is replayed at the next purge. Guarded by Mutex.
             */
            TVector<FActorId> PendingDestroys;
            /**
             * INFO: Written by the world provider tick and read through copyable leases on any
             *       thread, including after closure: relaxed atomic by design, no other field is
             *       published together with it.
             */
            TAtomic<UInt64> LastCompletedFrame{ 0ULL };
            TAtomic<Bool> bCloseRequested{ false };

            /** INFO: Last failure signatures already logged by the world module; reset on recovery where detectable. */
            TOptional<EWorldTickError> LastLoggedTickError;
            TOptional<FRenderSnapshotError> LastLoggedRenderError;
            TOptional<EReplicationError> LastLoggedReplicationError;
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
