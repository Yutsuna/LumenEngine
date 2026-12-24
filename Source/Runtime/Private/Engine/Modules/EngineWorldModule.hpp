/**
 * @file EngineWorldModule.hpp
 * @brief World provider, stable-order simulation scheduler and deferred world-storage drain.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/WorldService.hpp>

namespace Lumen
{

namespace Runtime
{
    namespace Internal
    {
        struct FActorTypeCatalog;
    } // namespace Internal

    class FEngineWorldModule final : public FEngineModule
    {
    public:

        explicit FEngineWorldModule ( FEngineBus &InBus ) noexcept;
        ~FEngineWorldModule () noexcept override;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        [[nodiscard]] TRuntimeResult<FWorldOwner> OnCreateWorld ( const FBusRequestContext &, const FWorldDesc &InDesc ) noexcept;
        [[nodiscard]] TRuntimeResult<void> OnShareWorld ( const FBusRequestContext &InContext,
                                                          const FWorldShare &InShare ) noexcept;
        [[nodiscard]] TRuntimeResult<FWorldControl> OnFindWorld ( const FBusRequestContext &InContext,
                                                                  const FWorldQuery &InQuery ) noexcept;
        [[nodiscard]] FWorldStatistics OnGetStatistics ( const FBusRequestContext &InContext,
                                                         const FWorldStatisticsQuery &InQuery ) noexcept;
        [[nodiscard]] TRuntimeResult<void> OnRegisterActorType ( const FBusRequestContext &InContext,
                                                                 const FActorTypeRegistration &InRegistration ) noexcept;
        void OnUnregisterOwner ( const FServiceOwnerRelease &InRelease ) noexcept;
        void OnTickUpdate ( const FBusFrameTick &InTick ) noexcept;
        /** @return The open world shared as InName, or null. */
        [[nodiscard]] TSharedPtr<Internal::FWorldLease> FindSharedWorld ( FStringView InName ) const noexcept;
        void RetireWorld ( USize InIndex ) noexcept;
        void DrainRetiredWorlds () noexcept;

    private:

        TSharedRef<Internal::FActorTypeCatalog> ActorTypes;
        TVector<TSharedPtr<Internal::FWorldLease>> Worlds;
        TVector<TSharedPtr<Internal::FWorldLease>> RetiredWorlds;
    };

} // namespace Runtime

} // namespace Lumen
