/**
 * @file ConsoleNoArguments.hpp
 * @brief The arguments of a console command that takes none.
 */

#pragma once

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FNoArguments
     * @brief Arguments of a command that takes none: it still is a reflected type, as the registrar requires.
     */
    struct FNoArguments final
    {
    };

} // namespace DevConsole

} // namespace Lumen
