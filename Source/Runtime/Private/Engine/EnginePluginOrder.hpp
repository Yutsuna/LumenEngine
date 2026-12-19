/**
 * @file EnginePluginOrder.hpp
 * @brief Validation and start order of the registered engine plugins.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EnginePlugin.hpp>

#include <Memory/Span.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @brief Indices of InPlugins in start order: prerequisites first, then by name, so the result
         *        never depends on the static-initialization order.
         * @return WiringError on an unnamed or factory-less plugin, a duplicate name, an unregistered
         *         dependency or a dependency cycle.
         */
        [[nodiscard]] TRuntimeResult<TVector<UInt32>> OrderEnginePlugins ( TSpan<const FEnginePluginDesc> InPlugins ) noexcept;

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
