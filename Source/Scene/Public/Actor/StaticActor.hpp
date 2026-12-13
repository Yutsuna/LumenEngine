/**
 * @file StaticActor.hpp
 * @brief Engine spatial actor carrying authored mesh content and an initial transform, no behaviour.
 */

#pragma once

#include <SceneExport.hpp>

#include <Actor/ActorProtocol.hpp>
#include <World/SpatialActor.hpp>

namespace Lumen
{

/**
 * @class AStaticActor
 * @brief A spatial actor for descriptive spawns: transform and mesh attachment are applied before activation.
 */
class SCENE_EXPORT AStaticActor final : public TSpatialActor<AStaticActor>
{
public:

    using Messages = TMessageList<>;

    using TSpatialActor::TSpatialActor;
};

} // namespace Lumen
