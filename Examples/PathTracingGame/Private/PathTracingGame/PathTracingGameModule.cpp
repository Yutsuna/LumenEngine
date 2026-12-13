/**
 * @file PathTracingGameModule.cpp
 * @brief Scene composition and input-to-engine translation.
 */

#include <PathTracingGame/PathTracingActions.hpp>
#include <PathTracingGame/PathTracingGameModule.hpp>

/**
 * Private
 */

namespace
{

/**
 * @struct FProp
 * @brief Scene content only: a primitive, a surface, a position. No light, no sky, no shader.
 */
struct FProp final
{
    Lumen::FPrimitiveDesc Primitive;
    Lumen::FSurfaceDesc Surface;
    Lumen::Maths::FVec3f Position;
};

constexpr FProp Props[] = {
    /* Ground: rough diffuse. */
    {
        .Primitive = { .Shape = Lumen::EPrimitiveShape::Plane, .Size = { 40.0F, 0.0F, 40.0F } },
        .Surface   = { .BaseColor = { 0.55F, 0.55F, 0.55F }, .Roughness = 0.9F },
        .Position  = { 0.0F, 0.0F, 0.0F },
    },
    /* Gold: smooth conductor. */
    {
        .Primitive = { .Shape = Lumen::EPrimitiveShape::Sphere, .Size = { 1.0F, 1.0F, 1.0F } },
        .Surface   = { .BaseColor = { 1.0F, 0.78F, 0.34F }, .Metallic = 1.0F, .Roughness = 0.15F },
        .Position  = { -3.0F, 0.5F, 0.0F },
    },
    /* Glass: refraction and caustics. */
    {
        .Primitive = { .Shape = Lumen::EPrimitiveShape::Sphere, .Size = { 1.0F, 1.0F, 1.0F } },
        .Surface   = { .BaseColor = { 1.0F, 1.0F, 1.0F }, .Roughness = 0.0F, .Transmission = 1.0F, .IOR = 1.5F },
        .Position  = { -1.8F, 0.5F, 0.0F },
    },
    /* Red plastic: diffuse base, clearcoat reflection. */
    {
        .Primitive = { .Shape = Lumen::EPrimitiveShape::Sphere, .Size = { 1.0F, 1.0F, 1.0F } },
        .Surface   = { .BaseColor = { 0.8F, 0.05F, 0.05F }, .Roughness = 0.35F, .Clearcoat = 1.0F },
        .Position  = { -0.6F, 0.5F, 0.0F },
    },
    /* Copper: rough conductor. */
    {
        .Primitive = { .Shape = Lumen::EPrimitiveShape::Cylinder, .Size = { 1.0F, 1.0F, 1.0F } },
        .Surface   = { .BaseColor = { 0.95F, 0.64F, 0.54F }, .Metallic = 1.0F, .Roughness = 0.35F },
        .Position  = { 0.6F, 0.5F, 0.0F },
    },
    /* Mirror: perfect specular. */
    {
        .Primitive = { .Shape = Lumen::EPrimitiveShape::Box, .Size = { 1.0F, 1.0F, 1.0F } },
        .Surface   = { .BaseColor = { 0.95F, 0.95F, 0.95F }, .Metallic = 1.0F, .Roughness = 0.0F },
        .Position  = { 1.8F, 0.5F, 0.0F },
    },
    /* Emitter: sampled as an area light by the integrator. */
    {
        .Primitive = { .Shape = Lumen::EPrimitiveShape::Sphere, .Size = { 0.5F, 0.5F, 0.5F } },
        .Surface   = { .BaseColor = { 1.0F, 1.0F, 1.0F }, .Emission = { 1.0F, 0.55F, 0.2F }, .EmissionStrength = 12.0F },
        .Position  = { 3.0F, 0.25F, 0.0F },
    },
};

} // namespace

/**
 * Public
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::PathTracingGame::FPathTracingGameModule::OnStartImpl () noexcept
{

    /**
     * INFO: Create the World.
     */

    LUMEN_EXPECT_INTO( World, CallService( Topics::World::Create, FWorldDesc{} ) );

    /**
     * INFO: Create the Camera.
     */

    const FOrbitDesc OrbitDesc{
        .World        = World,
        .InitialState = { .Distance = 9.0F, .Target = Maths::FVec3f{ 0.0F, 0.8F, 0.0F } },
    };
    LUMEN_EXPECT_INTO( Orbit, CallService( Topics::Orbit::Create, OrbitDesc ) );

    /**
     * INFO: Create the Environment. Sky, sun (direction, colour and angular size derived from time and
     *       location) and the analytic cloud layer are engine-owned: only the intent is described here.
     *       Every field has an engine default, so FEnvironmentDesc{ .World = World } is already a valid
     *       daylight scene.
     */

    const FEnvironmentDesc EnvironmentDesc{
        .World  = World,
        .Time   = { .Clock = 14H },
        .Clouds = { .Density = 0.45F },
    };
    LUMEN_EXPECT_INTO( Environment, CallService( Topics::Environment::Create, EnvironmentDesc ) );

    /**
     * INFO: Create the Props. Geometry comes from engine primitives, materials from engine surface
     *       descriptions. The world owns the spawned actors: the module keeps no reference to them.
     */

    for ( const FProp &Prop : Props )
    {
        LUMEN_EXPECT( Geometry, CallService( Topics::Renderer::CreatePrimitive, Prop.Primitive ) );
        LUMEN_EXPECT( Material,
                      CallService( Topics::Renderer::CreateMaterial,
                                   FMaterialDesc{ .Shader = {}, .Surface = TOptional<FSurfaceDesc>{ Prop.Surface } } ) );

        const FSpawnDesc SpawnDesc{
            .Transform = Maths::FMat4x4f::Translate( Prop.Position ),
            .Mesh      = TOptional<FMeshAttachment>{ FMeshAttachment{ .Geometry = Geometry, .Material = Material } },
        };
        LUMEN_TRY( World.Spawn<AStaticActor>( SpawnDesc ) );
    }

    /**
     * INFO: Open the Render Session in path tracing mode. The engine builds the acceleration structure,
     *       importance-samples sky, sun and emissives, accumulates samples while the scene is still and
     *       resets accumulation on any change (transform, camera, sun, clouds). Capacities derive from
     *       the world; readback follows the launch configuration.
     */

    const FRenderSessionDesc SessionDesc{
        .World       = World,
        .Technique   = ERenderTechnique::PathTracing,
        .PathTracing = { .MaxBounces = 8U, .TargetSamples = 2048U },
    };
    LUMEN_EXPECT_INTO( Session, CallService( Topics::Renderer::OpenSession, SessionDesc ) );

    /**
     * INFO: Subscribing to input actions.
     */

    LUMEN_TRY( Subscribe( Topics::Showcase::Action::Atmosphere, this, &FPathTracingGameModule::OnAtmosphereInput ) );
    LUMEN_TRY( Subscribe( Topics::Showcase::Action::Reset, this, &FPathTracingGameModule::OnResetInput ) );

    LUMEN_LOG_DISPLAY( Log, "Path tracing showcase ready." );
    return {};
}

/**
 * Private
 */

void Lumen::PathTracingGame::FPathTracingGameModule::OnAtmosphereInput ( const FInputAxis2D &InAxis ) noexcept
{
    /* Axes are held state (publishes on change only): the provider integrates these rates per frame. */
    Send( Topics::Environment::Drive, FEnvironmentDriveRequest{ .Target                 = FEnvironmentRef{ Environment },
                                                                .TimeRateHoursPerSecond = InAxis.X * 2.0F,
                                                                .CloudRatePerSecond     = InAxis.Y * 0.5F } );
}

/* */

void Lumen::PathTracingGame::FPathTracingGameModule::OnResetInput () noexcept
{
    Send( Topics::Orbit::Reset, FOrbitResetRequest{ .Target = FOrbitRef{ Orbit } } );
    Send( Topics::Environment::Reset, FEnvironmentResetRequest{ .Target = FEnvironmentRef{ Environment } } );
}

/* */

LUMEN_REGISTER_GAME_BOOTSTRAP( Lumen::PathTracingGame::FPathTracingGameModule );
