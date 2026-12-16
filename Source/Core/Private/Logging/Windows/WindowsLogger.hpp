/**
 * @file WindowsLogger.hpp
 * @brief Windows-specific console output helpers for the logger.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

    #include <Core/CoreTypes.hpp>

namespace Lumen
{

namespace Internal
{

    /**
     * @brief Writes the whole buffer to stdout, bypassing stdio buffering. Never allocates.
     * @return false on an unrecoverable I/O error.
     */
    Bool WriteStdout ( const AnsiChar *Data, USize Size ) noexcept;

    /**
     * @brief Legacy Windows consoles print ANSI escape sequences as garbage unless virtual terminal
     *        processing is enabled. No-op when stdout is redirected.
     */
    Bool EnableAnsiEscapeCodes () noexcept;

} // namespace Internal

} // namespace Lumen

#endif
