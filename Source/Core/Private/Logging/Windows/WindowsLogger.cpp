/**
 * @file WindowsLogger.cpp
 * @brief Windows-specific logger implementation.
 */

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

    #include <Logging/Windows/WindowsLogger.hpp>

extern "C"
{
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <io.h>
    #include <windows.h>
}

    #ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
        #define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
    #endif

namespace Lumen
{

namespace Internal
{

    Bool WriteStdout ( const AnsiChar *Data, USize Size ) noexcept
    {
        while ( Size > 0 )
        {
            const UInt32 Chunk  = Size > 0x40000000U ? 0x40000000U : static_cast<UInt32>( Size );
            const Int32 Written = ::_write( 1, Data, Chunk );

            if ( Written <= 0 )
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
        HANDLE Handle = ::GetStdHandle( STD_OUTPUT_HANDLE );
        DWORD Mode    = 0;

        if ( Handle != nullptr and Handle != INVALID_HANDLE_VALUE and ::GetConsoleMode( Handle, &Mode ) != 0 )
        {
            ::SetConsoleMode( Handle, Mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING );
        }
        return true;
    }

} // namespace Internal

} // namespace Lumen

#endif
