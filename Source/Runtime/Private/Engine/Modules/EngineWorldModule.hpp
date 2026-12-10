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
        void OnTickUpdate ( const FBusFrameTick &InTick ) noexcept;
        void RetireWorld ( USize InIndex ) noexcept;
        void DrainRetiredWorlds () noexcept;

    private:

        TVector<TSharedPtr<Internal::FWorldLease>> Worlds;
        TVector<TSharedPtr<Internal::FWorldLease>> RetiredWorlds;
    };

} // namespace Runtime

} // namespace Lumen
