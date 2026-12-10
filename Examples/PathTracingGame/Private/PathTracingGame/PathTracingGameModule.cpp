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

constexpr struct FPathTracingProps
{
    Lumen::FPrimitiveDesc Primitive;
    Lumen::FSurfaceDesc Surface;
    Lumen::Maths::FVec3f Position;
} DemoProps[] = {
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
    /* Brushed copper: anisotropic conductor. */
    {
        .Primitive = { .Shape = Lumen::EPrimitiveShape::Cylinder, .Size = { 1.0F, 1.0F, 1.0F } },
        .Surface   = { .BaseColor = { 0.95F, 0.64F, 0.54F }, .Metallic = 1.0F, .Roughness = 0.35F, .Anisotropy = 0.8F },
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

    const FOrbitDesc OrbitDesc = {
        .World        = World,
        .InitialState = { .Distance = 9.0F, .Target = Maths::FVec3f{ 0.0F, 0.8F, 0.0F } },
    };
    LUMEN_EXPECT_INTO( Orbit, CallService( Topics::Orbit::Create, OrbitDesc ) );

    /**
     * INFO: Create the Environment.
     *       Time is 24-hour clock.
     *       Sky, Sun derived from time and location.
     *       Volumetric clouds are engine-owned.
     */
    const FEnvironmentDesc EnvironmentDesc = {
        .World  = World,
        .Time   = { .Hours = 14H },
        .Clouds = { .Density = 0.5F },
    };
    LUMEN_EXPECT_INTO( Environment, CallService( Topics::Environment::Create, EnvironmentDesc ) );

    /**
     * INFO: Create the Props. Geometry comes from the engine primitives, materials from engine surface
     *       descriptions. The world owns the spawned actors: the module keep no reference to them.
     */

    for ( const FPathTracingProps &Prop : DemoProps )
    {
        LUMEN_EXPECT( Geometry, CallService( Topics::Renderer::CreatePrimitive, Prop.Primitive ) );
        LUMEN_EXPECT( Material, CallService( Topics::Renderer::CreateMaterial, FMaterialDesc{ .Surface = Prop.Surface } ) );

        const FSpawnDesc SpawnDesc = {
            .Mesh      = TOptional<FMeshAttachment>{ FMeshAttachment{ .Geometry = Geometry, .Material = Material } },
            .Transform = Maths::FMat4x4f::Translate( Prop.Position ),
        };
        LUMEN_TRY( World.Spawn<AStaticActor>( SpawnDesc ) );
    }

    /**
     * INFO: Subscribing to input actions.
     */

    LUMEN_TRY( Subscribe( Topics::Showcase::Action::Atmosphere, this, &FPathTracingGameModule::OnAtmosphereInput ) );
    LUMEN_TRY( Subscribe( Topics::Showcase::Action::Reset, this, &FPathTracingGameModule::OnResetInput ) );

    LUMEN_LOG_DISPLAY( Log, "Path tracing showcase ready." );
    return {};
}
