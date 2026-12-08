/**
 * @file TriangleTopics.hpp
 * @brief The game's own service surface on the bus.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <TriangleGame/TriangleMessages.hpp>

namespace Lumen
{

namespace Topics
{

    namespace Triangle
    {

        /** @brief Command topic: any module may drive the triangle spin. Failure is transport-only, like Window.SetTitle. */
        inline constexpr Runtime::TBusRequestTopic<TriangleGame::FTriangleSpinPayload, void> SetSpin{
            .Name = "Triangle.SetSpin",
        };

        /** @brief Last accepted spin command; late subscribers receive the current value. */
        inline constexpr Runtime::TBusTopic<TriangleGame::FTriangleSpinPayload> SpinChanged{
            .Name      = "Triangle.SpinChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

    } // namespace Triangle

} // namespace Topics

} // namespace Lumen
