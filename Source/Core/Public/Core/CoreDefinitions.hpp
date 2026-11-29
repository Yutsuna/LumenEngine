/**
 * @file CoreDefinitions.hpp
 * @brief Macros and platform definitions
 */

#pragma once

#if defined( __unix__ )
    #define LUMEN_PLATFORM_UNIX
#endif

/* */

#if defined( _WIN32 ) or defined( _WIN64 )
    #define LUMEN_PLATFORM_WINDOWS
#elif defined( __linux__ )
    #define LUMEN_PLATFORM_LINUX
#elif defined( __APPLE__ ) and defined( __MACH__ )
    #define LUMEN_PLATFORM_MACOS
#endif

/* */

#if defined( __i386__ ) or defined( _M_IX86 )
    #define LUMEN_ARCH_X86
#endif

#if defined( __x86_64__ ) or defined( _M_X64 )
    #define LUMEN_ARCH_X64

#elif defined( __aarch64__ ) or defined( __arm64__ ) or defined( _M_ARM64 )
    #define LUMEN_ARCH_ARM64

#endif

/* */

#if defined( LUMEN_PLATFORM_WINDOWS )
    #define LUMEN_PATH_SEPARATOR "\\"
    #define LUMEN_NEWLINE "\r\n"
    #define LUMEN_SHARED_LIB_EXTENSION ".dll"

#elif defined( LUMEN_PLATFORM_LINUX ) or defined( LUMEN_PLATFORM_MACOS )
    #define LUMEN_PATH_SEPARATOR "/"
    #define LUMEN_NEWLINE "\n"
    #define LUMEN_SHARED_LIB_EXTENSION ".so"

#else

#endif

/* */

#if defined( __clang__ )
    #define LUMEN_COMPILER_CLANG

#elif defined( __GNUC__ )
    #define LUMEN_COMPILER_GCC

#elif defined( _MSC_VER )
    #define LUMEN_COMPILER_MSVC

#endif

/* */

#if defined( LUMEN_COMPILER_CLANG ) || defined( LUMEN_COMPILER_GCC )
    #define LUMEN_UNUSED        __attribute__( ( unused ) )
    #if __cplusplus >= 201703L
        #define LUMEN_MAYBE_UNUSED  [[maybe_unused]]
    #else
        #define LUMEN_MAYBE_UNUSED  __attribute__( ( unused ) )
    #endif
#elif defined( LUMEN_COMPILER_MSVC ) && _MSVC_LANG >= 201703L
    #define LUMEN_UNUSED
    #define LUMEN_MAYBE_UNUSED  [[maybe_unused]]
#else
    #define LUMEN_UNUSED
    #define LUMEN_MAYBE_UNUSED
#endif

/* */

#if defined( __clang__ ) or defined( __GNUC__ )
    #define LUMEN_DISABLE_UBSAN __attribute__( ( no_sanitize( "undefined" ) ) )
#else
    #define LUMEN_DISABLE_UBSAN
#endif

/* */

#if defined( LUMEN_COMPILER_CLANG ) or defined( LUMEN_COMPILER_GCC )
    #define LUMEN_FORCE_INLINE inline __attribute__( ( always_inline ) )
    #define LUMEN_NO_INLINE __attribute__( ( noinline ) )
#elif defined( LUMEN_COMPILER_MSVC )
    #define LUMEN_FORCE_INLINE __forceinline
    #define LUMEN_NO_INLINE __declspec( noinline )
#else
    #define LUMEN_FORCE_INLINE inline
    #define LUMEN_NO_INLINE
#endif

/* */

#if defined( NDEBUG )
    #define LUMEN_ASSERT( Condition )                                                                                            \
        do                                                                                                                       \
        {                                                                                                                        \
        } while ( false )
#elif defined( LUMEN_COMPILER_CLANG ) or defined( LUMEN_COMPILER_GCC )
    #define LUMEN_ASSERT( Condition )                                                                                            \
        do                                                                                                                       \
        {                                                                                                                        \
            if ( not( Condition ) ) [[unlikely]]                                                                                 \
            {                                                                                                                    \
                __builtin_trap();                                                                                                \
            }                                                                                                                    \
        } while ( false )
#elif defined( LUMEN_COMPILER_MSVC )
    #define LUMEN_ASSERT( Condition )                                                                                            \
        do                                                                                                                       \
        {                                                                                                                        \
            if ( not( Condition ) ) [[unlikely]]                                                                                 \
            {                                                                                                                    \
                __debugbreak();                                                                                                  \
            }                                                                                                                    \
        } while ( false )
#endif

/* */

#define LUMEN_EXIT_SUCCESS 0
#define LUMEN_EXIT_FAILURE 84
