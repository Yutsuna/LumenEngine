/**
 * @file EngineRendererSettingsModule.cpp
 * @brief Console surface of the renderer: the live technique and the path tracing budget.
 */

#include <Engine/Modules/EngineRendererSettingsModule.hpp>

#include <Console/ConsoleRegistrar.hpp>

#include <Meta/Reflection.hpp>

#include <format>

/**
 * Private
 */

namespace
{

[[nodiscard]] Lumen::Script::FScriptError MakeScriptError ( const Lumen::Script::EScriptErrorCode InCode,
                                                            Lumen::FString InMessage ) noexcept
{
    return Lumen::Script::FScriptError{ .Code = InCode, .Message = std::move( InMessage ) };
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::FEngineRendererSettingsModule::FEngineRendererSettingsModule ( FEngineBus &InBus ) noexcept
    : FEngineModule( InBus, "RendererSettings" )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRendererSettingsModule::OnStartImpl () noexcept
{
    Subscribe( Topics::Renderer::TechniqueChanged, this, &FEngineRendererSettingsModule::OnTechniqueChanged,
               EBusTopicNeed::Optional );

    /**
     * INFO: Commands are fire-and-forget, so the sender is the only one who can refuse early; every
     *       refusal below is also what the renderer provider would log.
     */
    FConsoleRegistrar Console{ GetProviderScope() };
    LUMEN_TRY( Console.Variable( "Renderer.Technique", "Shading technique of the open session; applies on the next frame.", this,
                                 &FEngineRendererSettingsModule::GetTechnique, &FEngineRendererSettingsModule::SetTechnique ) );
    LUMEN_TRY( Console.Variable( "Renderer.PathTracing.MaxBounces", "Path length, 1 to 32.", this,
                                 &FEngineRendererSettingsModule::GetMaxBounces, &FEngineRendererSettingsModule::SetMaxBounces ) );
    LUMEN_TRY( Console.Variable( "Renderer.PathTracing.TargetSamples", "Samples after which accumulation stops; 0 never stops.",
                                 this, &FEngineRendererSettingsModule::GetTargetSamples,
                                 &FEngineRendererSettingsModule::SetTargetSamples ) );
    LUMEN_TRY( Console.Variable( "Renderer.PathTracing.bDenoise", "Filters the lighting spatially.", this,
                                 &FEngineRendererSettingsModule::GetDenoise, &FEngineRendererSettingsModule::SetDenoise ) );
    LUMEN_TRY( Console.Variable( "Renderer.PathTracing.bAutoExposure", "Scales the exposure with the environment light level.",
                                 this, &FEngineRendererSettingsModule::GetAutoExposure,
                                 &FEngineRendererSettingsModule::SetAutoExposure ) );
    LUMEN_TRY( Console.Variable( "Renderer.PathTracing.Exposure", "Linear exposure of the resolve pass, finite and above 0.",
                                 this, &FEngineRendererSettingsModule::GetExposure,
                                 &FEngineRendererSettingsModule::SetExposure ) );
    return {};
}

/**
 * Private
 */

void Lumen::Runtime::FEngineRendererSettingsModule::OnTechniqueChanged ( const FRenderTechniqueState &InState ) noexcept
{
    State = InState;
}

/* */

Lumen::ERenderTechnique Lumen::Runtime::FEngineRendererSettingsModule::GetTechnique () const noexcept
{
    return State.Technique;
}

/* */

Lumen::Script::TScriptResult<void>
Lumen::Runtime::FEngineRendererSettingsModule::SetTechnique ( const ERenderTechnique &InValue ) noexcept
{
    if ( not State.bSessionOpen )
    {
        return MakeUnexpected( MakeScriptError( Script::EScriptErrorCode::Unavailable, "No render session is open." ) );
    }
    if ( not State.Allows( InValue ) )
    {
        return MakeUnexpected( MakeScriptError(
            Script::EScriptErrorCode::Rejected,
            std::format( "The open session does not allow the {} technique: it was not part of its allowed techniques "
                         "(FRenderSessionDesc::AllowedTechniques) or live switching is disabled "
                         "(RenderingConfig.bAllowLiveTechniqueSwitch).",
                         Meta::EnumName( InValue ) ) ) );
    }

    Send( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique = InValue, .PathTracing = State.PathTracing } );
    return {};
}

/* */

Lumen::UInt32 Lumen::Runtime::FEngineRendererSettingsModule::GetMaxBounces () const noexcept
{
    return State.PathTracing.MaxBounces;
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Runtime::FEngineRendererSettingsModule::SetMaxBounces ( const UInt32 &InValue ) noexcept
{
    FPathTracingDesc Edited = State.PathTracing;
    Edited.MaxBounces       = InValue;
    return ApplyPathTracing( Edited );
}

/* */

Lumen::UInt32 Lumen::Runtime::FEngineRendererSettingsModule::GetTargetSamples () const noexcept
{
    return State.PathTracing.TargetSamples;
}

/* */

Lumen::Script::TScriptResult<void>
Lumen::Runtime::FEngineRendererSettingsModule::SetTargetSamples ( const UInt32 &InValue ) noexcept
{
    FPathTracingDesc Edited = State.PathTracing;
    Edited.TargetSamples    = InValue;
    return ApplyPathTracing( Edited );
}

/* */

Lumen::Bool Lumen::Runtime::FEngineRendererSettingsModule::GetDenoise () const noexcept
{
    return State.PathTracing.bDenoise;
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Runtime::FEngineRendererSettingsModule::SetDenoise ( const Bool &InValue ) noexcept
{
    FPathTracingDesc Edited = State.PathTracing;
    Edited.bDenoise         = InValue;
    return ApplyPathTracing( Edited );
}

/* */

Lumen::Bool Lumen::Runtime::FEngineRendererSettingsModule::GetAutoExposure () const noexcept
{
    return State.PathTracing.bAutoExposure;
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Runtime::FEngineRendererSettingsModule::SetAutoExposure ( const Bool &InValue ) noexcept
{
    FPathTracingDesc Edited = State.PathTracing;
    Edited.bAutoExposure    = InValue;
    return ApplyPathTracing( Edited );
}

/* */

Lumen::Float32 Lumen::Runtime::FEngineRendererSettingsModule::GetExposure () const noexcept
{
    return State.PathTracing.Exposure;
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Runtime::FEngineRendererSettingsModule::SetExposure ( const Float32 &InValue ) noexcept
{
    FPathTracingDesc Edited = State.PathTracing;
    Edited.Exposure         = InValue;
    return ApplyPathTracing( Edited );
}

/* */

Lumen::Script::TScriptResult<void>
Lumen::Runtime::FEngineRendererSettingsModule::ApplyPathTracing ( const FPathTracingDesc &InEdited ) noexcept
{
    if ( not State.bSessionOpen )
    {
        return MakeUnexpected( MakeScriptError( Script::EScriptErrorCode::Unavailable, "No render session is open." ) );
    }

    const TExpected<void, FRendererError> Valid = InEdited.Validate();
    if ( not Valid ) [[unlikely]]
    {
        return MakeUnexpected( MakeScriptError( Script::EScriptErrorCode::InvalidArguments, Valid.Error().Message ) );
    }

    State.PathTracing = InEdited;
    if ( State.Technique == ERenderTechnique::PathTracing )
    {
        Send( Topics::Renderer::SetTechnique,
              FRenderTechniqueRequest{ .Technique = ERenderTechnique::PathTracing, .PathTracing = InEdited } );
    }
    return {};
}
