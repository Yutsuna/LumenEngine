/**
 * @file ConsoleTopics.hpp
 * @brief Finds bus topics by the name a user typed.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/BusScriptCodec.hpp>
#include <Engine/EngineBus.hpp>

#include <String/StringView.hpp>

#include <Templates/Optional.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @brief The scriptable topic called InName: the exact name first, then ignoring case.
     * @return Empty when no live topic of the bus answers by name.
     */
    [[nodiscard]] TOptional<Runtime::FBusScriptTopic> FindConsoleTopic ( const Runtime::FEngineBus &InBus,
                                                                         FStringView InName ) noexcept;

} // namespace DevConsole

} // namespace Lumen
