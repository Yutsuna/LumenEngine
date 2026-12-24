/**
 * @file EngineRuntimeSettingsModule.hpp
 * @brief Live runtime loop settings service.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <Services/RuntimeService.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineRuntimeSettingsModule
     * @brief Applies validated settings to the loop's configuration fields.
     */
    class FEngineRuntimeSettingsModule final : public FEngineModule
    {
    public:

        FEngineRuntimeSettingsModule ( FEngineBus &InBus, UInt32 &InOutMaxFrameRate, Float64 &InOutMaxFrameTime ) noexcept;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;

    private:

        [[nodiscard]] FRuntimeLoopSettings OnGetLoopSettings ( const FBusRequestContext &InContext,
                                                               const FRuntimeServiceQuery &InQuery ) noexcept;
        [[nodiscard]] FRuntimeLoopSettingsResult OnSetLoopSettings ( const FBusRequestContext &InContext,
                                                                     const FRuntimeLoopSettings &InSettings ) noexcept;

    private:

        UInt32 &MaxFrameRate;
        Float64 &MaxFrameTime;
    };

} // namespace Runtime

} // namespace Lumen
