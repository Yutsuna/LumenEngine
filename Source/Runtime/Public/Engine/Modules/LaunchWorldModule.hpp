/**
 * @file LaunchWorldModule.hpp
 * @brief Owns the registered worlds and their centralized variable tick.
 */

#pragma once

#include <RuntimeExport.hpp>

#include <Engine/LaunchEngineModule.hpp>
#include <Services/WorldService.hpp>

namespace Lumen
{

namespace Launch
{

    /**
     * @class FLaunchWorldModule
     * @brief Stable-order world scheduler using FWorld::TryTick exactly once per world and frame.
     */
    class RUNTIME_EXPORT FLaunchWorldModule final : public TModule<FLaunchWorldModule>, public IWorldService
    {
    public:

        using FProvides                       = TModuleList<IWorldService>;
        static constexpr ETickPhase TickPhase = ETickPhase::Update;

        ~FLaunchWorldModule () noexcept override;

        [[nodiscard]] TLaunchResult<FWorldHandle> CreateWorld ( const FWorldDesc &InDesc ) noexcept override;
        void Tick ( Float64 InDeltaSeconds, Float64 InAlpha ) noexcept override;
        [[nodiscard]] TOptional<EWorldTickError> GetLastTickError () const noexcept;

    private:

        void ReleaseWorld ( Internal::FWorldLease &InLease ) noexcept;

    private:

        TVector<TSharedPtr<Internal::FWorldLease>> Worlds;
        TOptional<EWorldTickError> LastTickError;

        friend class FWorldHandle;
    };

} // namespace Launch

} // namespace Lumen
