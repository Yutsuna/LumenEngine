/**
 * @file SpatialActor.hpp
 * @brief Typed actor base owning its spatial context, injected by the world at spawn.
 * @details The spatial registry never appears in a game actor constructor or member: FWorld builds the
 *          FActorContext and hands it to the actor during the atomic spatial spawn, before activation.
 */

#pragma once

#include <SceneExport.hpp>

#include <Actor/ActorTypes.hpp>
#include <Actor/TypedActor.hpp>

#include <Maths/Matrix.hpp>

#include <World/WorldSpatialRegistry.hpp>

namespace Lumen
{

/**
 * @struct FActorContext
 * @brief Spawn context handed by the world to a spatial actor: identity plus its spatial registry.
 * @details The registry reference is non-nullable by construction and lives as long as the world.
 */
struct SCENE_EXPORT FActorContext final
{
    FActorId Id = InvalidActorId;
    FSpatialRegistry &SpatialRegistry;

    FActorContext ( const FActorId InId, FSpatialRegistry &InSpatialRegistry ) noexcept;
};

namespace Concepts
{

    /**
     * @concept CSpatialActor
     * @brief An actor type deriving from TSpatialActor, constructible from an FActorContext.
     */
    template <typename TActorType>
    concept CSpatialActor = requires { typename TActorType::SpatialActorMarker; };

} // namespace Concepts

/**
 * @class TSpatialActor
 * @brief Typed actor base with deduplicated transform publication into the world spatial registry.
 * @details SetTransform is called from the actor's confined callbacks only (OnSpawn in control, Handle and
 *          ticks on the phase worker). Matrices are not validated: a non-finite transform is garbage-in.
 */
template <typename TDerived> class TSpatialActor : public TActor<TDerived>
{
public:

    using SpatialActorMarker = void;

    /**
     * INFO: Public by necessity: the world spawn trait and MakeShared construct derived actors through the
     *       inherited constructor, and an inheriting constructor keeps the access of this base declaration.
     */
    explicit TSpatialActor ( const FActorContext &InContext ) noexcept;

protected:

    /** @brief Publishes a transform, dropping a matrix identical to the last published one. */
    void SetTransform ( const Maths::FMat4x4f &InTransform ) noexcept;

private:

    FSpatialRegistry &Registry;
    Maths::FMat4x4f LastTransform = Maths::FMat4x4f::Identity();
    Bool bHasTransform            = false;
};

} // namespace Lumen

#include "Inline/SpatialActor.inl"
