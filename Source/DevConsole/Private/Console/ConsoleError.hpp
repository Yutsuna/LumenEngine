/**
 * @file ConsoleError.hpp
 * @brief Construction of console script errors.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>
#include <Templates/Unexpected.hpp>

namespace Lumen
{

namespace DevConsole
{

    /** @brief A console failure carrying InCode and InMessage. */
    [[nodiscard]] inline TUnexpected<Script::FScriptError> MakeConsoleRefusal ( const Script::EScriptErrorCode InCode,
                                                                                FString InMessage ) noexcept
    {
        return MakeUnexpected( Script::FScriptError{ .Code = InCode, .Message = std::move( InMessage ) } );
    }

} // namespace DevConsole

} // namespace Lumen
