/**
 * @file PathTracingActions.hpp
 * @brief Default input bindings for the path tracing example.
 */

#pragma once

#include <Services/InputService.hpp>

namespace Lumen
{

namespace Topics
{

    namespace Action
    {

        inline constexpr EKeys::Type TimeBackKeys[]    = { EKeys::Left };
        inline constexpr EKeys::Type TimeForwardKeys[] = { EKeys::Right };
        inline constexpr EKeys::Type MoreCloudsKeys[]  = { EKeys::Up };
        inline constexpr EKeys::Type FewerCloudsKeys[] = { EKeys::Down };
        inline constexpr EKeys::Type ResetKeys[]       = { EKeys::R };

        inline constexpr FInputAxis2DAction Atmosphere{
            .Name  = "Showcase.Atmosphere",
            .Left  = TimeBackKeys,
            .Right = TimeForwardKeys,
            .Up    = MoreCloudsKeys,
            .Down  = FewerCloudsKeys,
        };

        inline constexpr FInputButtonAction Reset{
            .Name = "Showcase.Reset",
            .Keys = ResetKeys,
        };

    } // namespace Action

} // namespace Topics

} // namespace Lumen
