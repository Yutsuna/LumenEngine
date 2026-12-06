/**
 * @file EngineWorldModule.hpp
 * @brief World provider and stable-order simulation scheduler.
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

        [[nodiscard]] TRuntimeResult<FWorldHandle> OnCreateWorld ( const FWorldDesc &InDesc ) noexcept;
        void OnTickUpdate ( const FBusFrameTick &InTick ) noexcept;
        void ReleaseWorld ( Internal::FWorldLease &InLease ) noexcept;

    private:

        TVector<TSharedPtr<Internal::FWorldLease>> Worlds;
        friend class Lumen::FWorldHandle;
    };

} // namespace Runtime

} // namespace Lumen
