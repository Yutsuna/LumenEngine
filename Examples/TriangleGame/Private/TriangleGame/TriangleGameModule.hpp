/**
 * @file TriangleGameModule.hpp
 * @brief Bus glue: translates input into journaled messages, composes services, exposes Triangle topics.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Logging/LoggingCategory.hpp>

#include <Actor/ActorMessage.hpp>
#include <Engine/EngineModule.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Services/InputService.hpp>
#include <Services/RendererService.hpp>
#include <Services/WorldService.hpp>
#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <TriangleGame/TriangleMessages.hpp>

namespace Lumen
{

namespace TriangleGame
{

    extern const FLogCategory TriangleLog;

    /**
     * @class FTriangleGameModule
     * @brief Owns the world lease and the render session; no gameplay state.
     * @details Every registration is tracked by FEngineModule and detached on stop.
     */
    class FTriangleGameModule final : public Runtime::FEngineModule
    {
    public:

        explicit FTriangleGameModule ( Runtime::FEngineBus &InBus ) noexcept;
        ~FTriangleGameModule () noexcept override = default;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        void OnKeyDown ( const FInputKeyDown &InEvent ) noexcept;
        void OnKeyUp ( const FInputKeyUp &InEvent ) noexcept;
        void OnTickFailed ( const EWorldTickError &InError ) noexcept;
        void OnRenderStatus ( const FRenderFrameStatus &InStatus ) noexcept;
        void OnSetSpin ( const FTriangleSpinPayload &InSpin ) noexcept;

        void PostSpin () noexcept;
        void ResetTriangle () noexcept;
        void ApplySpin ( const FTriangleSpinPayload &InSpin ) noexcept;
        void PostToTriangle ( const FMessage &InMessage, const FTriangleSpinPayload &InRetainedSpin ) noexcept;

    private:

        static constexpr Float32 SpinSpeed = 1.6F;

        FWorldHandle World;
        FRenderSession Session;
        FShaderProgramLoader ShaderLoader;
        ActorID Triangle = InvalidActorID;

        Bool bLeft      = false;
        Bool bRight     = false;
        Bool bUp        = false;
        Bool bDown      = false;
        Bool bPresented = false;
    };

} // namespace TriangleGame

} // namespace Lumen
