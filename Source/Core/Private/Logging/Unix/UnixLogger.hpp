/**
 * @file UnixLogger.hpp
 * @brief Unix-specific console output helpers for the logger.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_UNIX ) || defined( LUMEN_PLATFORM_MACOS )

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

    /** @brief No-op on Unix: terminals understand ANSI escape sequences natively. */
    Bool EnableAnsiEscapeCodes () noexcept;

} // namespace Internal

} // namespace Lumen

#endif
