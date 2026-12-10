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

        /**
         * @brief Command topic: any module may drive the triangle spin, routed to the actor mailbox.
         * @details Delivery is asynchronous and no outcome is returned: acceptance is observable through
         *       SpinChanged, and a rejected payload is logged by the engine at dispatch. Several
         *       sources are allowed; the last command wins.
         */
        inline constexpr Runtime::TBusCommandTopic<TriangleGame::FSetSpin> SetSpin{
            .Name = "Triangle.SetSpin",
        };

        /**
         * @brief Projection chosen by the actor: the spin it currently applies. Latest: late subscribers
         *         receive the current value.
         */
        inline constexpr Runtime::TBusEventTopic<TriangleGame::FSpinChanged> SpinChanged{
            .Name      = "Triangle.SpinChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

    } // namespace Triangle

} // namespace Topics

} // namespace Lumen
