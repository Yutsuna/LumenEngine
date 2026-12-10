/**
 * @file TriangleActions.hpp
 * @brief Default input bindings for the triangle example.
 */

#pragma once

#include <Services/InputService.hpp>

namespace Lumen
{

namespace Topics
{

    namespace Triangle
    {

        namespace Action
        {

            inline constexpr EKeys::Type SpinLeftKeys[]  = { EKeys::Left, EKeys::A };
            inline constexpr EKeys::Type SpinRightKeys[] = { EKeys::Right, EKeys::D };
            inline constexpr EKeys::Type SpinUpKeys[]    = { EKeys::Up, EKeys::W };
            inline constexpr EKeys::Type SpinDownKeys[]  = { EKeys::Down, EKeys::S };
            inline constexpr EKeys::Type ResetKeys[]     = { EKeys::R };

            inline constexpr FInputAxis2DAction Spin{
                .Name  = "Triangle.Spin",
                .Left  = SpinLeftKeys,
                .Right = SpinRightKeys,
                .Up    = SpinUpKeys,
                .Down  = SpinDownKeys,
            };

            inline constexpr FInputButtonAction Reset{
                .Name = "Triangle.Reset",
                .Keys = ResetKeys,
            };

        } // namespace Action

    } // namespace Triangle

} // namespace Topics

} // namespace Lumen
