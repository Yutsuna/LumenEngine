/**
 * @file LoggerPlatform.hpp
 * @brief Selects the platform-specific console output helpers used by the logger.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )
    #include <Logging/Windows/WindowsLogger.hpp>
#elif defined( LUMEN_PLATFORM_UNIX ) or defined( LUMEN_PLATFORM_MACOS )
    #include <Logging/Unix/UnixLogger.hpp>
#else

    #warning "LoggerPlatform.hpp: Unknown platform, using default stdio platform logger."

    #include <Core/CoreTypes.hpp>

    #include <cstdio>

namespace Lumen
{

namespace Internal
{

    inline Bool WriteStdout ( const AnsiChar *const Data, USize Size ) noexcept
    {
        return std::fwrite( Data, 1, Size, stdout ) == Size;
    }

    inline Bool EnableAnsiEscapeCodes () noexcept
    {
        return true;
    }

} // namespace Internal

} // namespace Lumen

#endif
