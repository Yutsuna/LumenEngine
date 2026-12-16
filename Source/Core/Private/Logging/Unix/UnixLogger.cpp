/**
 * @file UnixLogger.cpp
 * @brief Unix-specific logger implementation.
 */

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_UNIX ) || defined( LUMEN_PLATFORM_MACOS )

    #include <Logging/Unix/UnixLogger.hpp>

extern "C"
{
    #include <errno.h>
    #include <unistd.h>
}

namespace Lumen
{

namespace Internal
{

    Bool WriteStdout ( const AnsiChar *Data, USize Size ) noexcept
    {
        while ( Size > 0 )
        {
            const ISize Written = ::write( STDOUT_FILENO, Data, Size );

            if ( Written < 0 )
            {
                if ( errno == EINTR )
                {
                    continue;
                }
                return false;
            }
            if ( Written == 0 )
            {
                return false;
            }
            Data += Written;
            Size -= static_cast<USize>( Written );
        }
        return true;
    }

    Bool EnableAnsiEscapeCodes () noexcept
    {
        return true;
    }

} // namespace Internal

} // namespace Lumen

#endif
