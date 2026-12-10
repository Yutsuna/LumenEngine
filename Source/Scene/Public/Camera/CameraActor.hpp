/**
 * @file CameraActor.hpp
 * @brief Typed spatial actor translating camera messages into world pose and camera component updates.
 */

#pragma once

#include <SceneExport.hpp>

#include <Actor/ActorProtocol.hpp>
#include <Camera/CameraRegistry.hpp>
#include <Camera/CameraTypes.hpp>
#include <Messages/EngineMessageTypes.hpp>
#include <World/SpatialActor.hpp>

namespace Lumen
{

/**
 * @class ACameraActor
 * @brief Applies camera pose, look-at, projection and activation messages to the world registries.
 */
class SCENE_EXPORT ACameraActor final : public TSpatialActor<ACameraActor>
{
public:

    using Messages = TMessageList<FCameraPosePayload, FCameraLookAtPayload, FCameraParamsPayload, FCameraActivePayload>;

    ACameraActor ( const FActorContext &InContext, FCameraComponentRegistry &InCameras ) noexcept;

public:

    void Handle ( const FCameraPosePayload &InPose ) noexcept;
    void Handle ( const FCameraLookAtPayload &InLookAt ) noexcept;
    void Handle ( const FCameraParamsPayload &InParams ) noexcept;
    void Handle ( const FCameraActivePayload &InActive ) noexcept;

private:

    /** @brief Publishes a Camera-to-World matrix and its rigidly inverted View to both registries. */
    void PublishPose ( const Maths::FMat4x4f &InWorldTransform ) noexcept;

private:

    FCameraComponentRegistry *Cameras = nullptr;
};

} // namespace Lumen
