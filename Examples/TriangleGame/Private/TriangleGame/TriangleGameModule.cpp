/**
 * @file TriangleGameModule.cpp
 * @brief Scene composition and input-to-actor translation.
 */

#include <TriangleGame/TriangleActions.hpp>
#include <TriangleGame/TriangleGameModule.hpp>
#include <TriangleGame/TriangleTopics.hpp>

/**
 * Private
 */

namespace
{

/**
 * INFO: Triangle Position Geometry
 */

constexpr Lumen::Maths::FVec3f TrianglePositions[] = {
    { 0.0F, 0.62F, 0.0F },
    { -0.62F, -0.45F, 0.0F },
    { 0.62F, -0.45F, 0.0F },
};
constexpr Lumen::Maths::FVec3f TriangleColors[] = {
    { 1.0F, 0.25F, 0.2F },
    { 0.2F, 1.0F, 0.35F },
    { 0.25F, 0.45F, 1.0F },
};
constexpr Lumen::UInt32 TriangleIndices[] = { 0U, 1U, 2U };

inline Lumen::FGeometryDesc MakeTriangleGeometry () noexcept
{
    return {
        .Positions = { TrianglePositions },
        .Colors    = { TriangleColors },
        .Indices   = { TriangleIndices },
    };
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::TriangleGame::FTriangleGameModule::OnStartImpl () noexcept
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
        .InitialState = { .Distance = 4.0F, .Target = Maths::FVec3f{ 0.0F } },
    };
    LUMEN_EXPECT_INTO( Orbit, CallService( Topics::Orbit::Create, OrbitDesc ) );

    /**
     * INFO: Create the Triangle.
     */

    LUMEN_EXPECT( Geometry, CallService( Topics::Renderer::CreateGeometry, MakeTriangleGeometry() ) );
    LUMEN_EXPECT( Material, CallService( Topics::Renderer::CreateMaterial,
                                         FMaterialDesc{ .Shader = "Triangle", .Cull = ERenderCullMode::None } ) );

    const FSpawnDesc SpawnDesc{
        .Mesh = TOptional<FMeshAttachment>{ FMeshAttachment{ .Geometry = Geometry, .Material = Material } },
    };
    LUMEN_EXPECT_INTO( Triangle, World.Spawn<ATriangleActor>( SpawnDesc ) );

    /**
     * INFO: Open the Render Session. Capacities derive from the world; readback follow the launch configuration.
     */

    LUMEN_EXPECT_INTO( Session, CallService( Topics::Renderer::OpenSession, FRenderSessionDesc{ .World = World } ) );

    /**
     * INFO: Wiring inputs actions to the Triangle actor.
     */

    Route( Topics::Triangle::SetSpin, Triangle );
    Relay( Triangle, Topics::Triangle::SpinChanged );

    /**
     * INFO: Subscribing to input actions.
     */

    LUMEN_TRY( Subscribe( Topics::Triangle::Action::Spin, this, &FTriangleGameModule::OnSpinInput ) );
    LUMEN_TRY( Subscribe( Topics::Triangle::Action::Reset, this, &FTriangleGameModule::OnResetInput ) );

    LUMEN_LOG_DISPLAY( Log, "Triangle ready." );
    return {};
}

/**
 * Private
 */

void Lumen::TriangleGame::FTriangleGameModule::OnSpinInput ( const FInputAxis2D &InAxis ) noexcept
{
    Send( Topics::Triangle::SetSpin, FSetSpin{ .Yaw = InAxis.X, .Pitch = InAxis.Y } );
}

/* */

void Lumen::TriangleGame::FTriangleGameModule::OnResetInput () noexcept
{
    Send( Topics::Orbit::Reset, FOrbitResetRequest{ .Target = Orbit } );
    Triangle.Tell( FResetPose{} );
}

/* */

LUMEN_REGISTER_GAME_BOOTSTRAP( Lumen::TriangleGame::FTriangleGameModule );
