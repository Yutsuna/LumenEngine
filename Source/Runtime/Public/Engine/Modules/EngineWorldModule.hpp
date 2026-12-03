/**
 * @file EngineWorldModule.hpp
 * @brief World provider: responds to creation requests, ticks on Frame.Update, publishes failures.
 */

#pragma once

#include <RuntimeExport.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <Services/WorldService.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineWorldModule
     * @brief Stable-order scheduler; FWorld::TryTick exactly once per world and frame.
     */
    class RUNTIME_EXPORT FEngineWorldModule final : public FEngineModule
    {
    public:

        explicit FEngineWorldModule ( FEngineBus &InBus ) noexcept;
        ~FEngineWorldModule () noexcept override;

    public:

        [[nodiscard]] TRuntimeResult<void> OnStart () noexcept override;
        void OnStop () noexcept override;

    private:

        [[nodiscard]] TRuntimeResult<FWorldHandle> OnCreateWorld ( const FWorldDesc &InDesc ) noexcept;
        void OnTickUpdate ( const FBusFrameTick &InTick ) noexcept;
        void ReleaseWorld ( Internal::FWorldLease &InLease ) noexcept;

    private:

        TVector<TSharedPtr<Internal::FWorldLease>> Worlds;

        friend class FWorldHandle;
    };

} // namespace Runtime

} // namespace Lumen
