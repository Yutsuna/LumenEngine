/**
 * @file WindowEventSink.hpp
 * @brief Internal native-window event bridge between Launch providers.
 */

#pragma once

#include <Core/CoreTypes.hpp>

namespace Lumen
{
class FGenericWindow;

namespace Launch
{
    /**
     * @class IWindowEventSink
     * @brief Receives native window events without adding them to the input contract.
     */
    class IWindowEventSink
    {
    public:

        virtual ~IWindowEventSink () noexcept                                    = default;
        virtual void OnWindowResized ( const FGenericWindow &InWindow ) noexcept = 0;
    };
} // namespace Launch
} // namespace Lumen
