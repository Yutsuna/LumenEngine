/**
 * @file PlatformDynamicLibrary.cpp
 * @brief Native dynamic-library loading with immediate error ownership.
 */

#include <HAL/PlatformDynamicLibrary.hpp>

#include <Core/CoreDefinitions.hpp>

extern "C"
{
#if defined( LUMEN_PLATFORM_WINDOWS )
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
#elif defined( LUMEN_PLATFORM_UNIX )
    #include <dlfcn.h>
#endif
}


#include <string>

/**
 * Public
 */

Lumen::HAL::FPlatformDynamicLibrary::FPlatformDynamicLibrary ( void *const InHandle ) noexcept : Handle( InHandle )
{
    /* */
}

Lumen::HAL::FPlatformDynamicLibrary::FPlatformDynamicLibrary ( FPlatformDynamicLibrary &&InOther ) noexcept
    : Handle( InOther.Handle )
{
    InOther.Handle = nullptr;
}

Lumen::HAL::FPlatformDynamicLibrary &Lumen::HAL::FPlatformDynamicLibrary::operator=( FPlatformDynamicLibrary &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Unload();
        Handle         = InOther.Handle;
        InOther.Handle = nullptr;
    }
    return *this;
}

Lumen::HAL::FPlatformDynamicLibrary::~FPlatformDynamicLibrary () noexcept
{
    Unload();
}

Lumen::TExpected<Lumen::HAL::FPlatformDynamicLibrary, Lumen::HAL::FDynamicLibraryError>
Lumen::HAL::FPlatformDynamicLibrary::Load ( const FStringView InPath ) noexcept
{
    const FString TerminatedPath( InPath );

#if defined( LUMEN_PLATFORM_WINDOWS )
    void *const HandleValue =
        reinterpret_cast<void *>( LoadLibraryExA( TerminatedPath.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH ) );
    if ( HandleValue == nullptr )
    {
        return MakeUnexpected( FDynamicLibraryError{ "LoadLibrary failed with OS error " + std::to_string( GetLastError() ) } );
    }

#elif defined( LUMEN_PLATFORM_UNIX )
    void *const HandleValue = dlopen( TerminatedPath.c_str(), RTLD_NOW | RTLD_LOCAL );
    if ( HandleValue == nullptr )
    {
        const AnsiChar *const Error = dlerror();
        return MakeUnexpected( FDynamicLibraryError{ Error != nullptr ? FString( Error ) : FString( "dlopen failed" ) } );
    }

#else
    return MakeUnexpected( FDynamicLibraryError{ "Dynamic libraries are unsupported on this platform" } );

#endif
    return FPlatformDynamicLibrary( HandleValue );
}

Lumen::TExpected<void *, Lumen::HAL::FDynamicLibraryError>
Lumen::HAL::FPlatformDynamicLibrary::GetSymbol ( const FStringView InName ) const noexcept
{
    if ( Handle == nullptr )
    {
        return MakeUnexpected( FDynamicLibraryError{ "The dynamic library is not loaded" } );
    }
    const FString TerminatedName( InName );

#if defined( LUMEN_PLATFORM_WINDOWS )
    void *const Symbol = reinterpret_cast<void *>( GetProcAddress( static_cast<HMODULE>( Handle ), TerminatedName.c_str() ) );
    if ( Symbol == nullptr )
    {
        return MakeUnexpected(
            FDynamicLibraryError{ "GetProcAddress failed with OS error " + std::to_string( GetLastError() ) } );
    }

#elif defined( LUMEN_PLATFORM_UNIX )
    static_cast<void>( dlerror() );
    void *const Symbol          = dlsym( Handle, TerminatedName.c_str() );
    const AnsiChar *const Error = dlerror();
    if ( Error != nullptr )
    {
        return MakeUnexpected( FDynamicLibraryError{ FString( Error ) } );
    }

#else
    return MakeUnexpected( FDynamicLibraryError{ "Dynamic symbols are unsupported on this platform" } );

#endif
    return Symbol;
}

void Lumen::HAL::FPlatformDynamicLibrary::Unload () noexcept
{
    if ( Handle == nullptr )
    {
        return;
    }

#if defined( LUMEN_PLATFORM_WINDOWS )
    static_cast<void>( FreeLibrary( static_cast<HMODULE>( Handle ) ) );

#elif defined( LUMEN_PLATFORM_UNIX )
    static_cast<void>( dlclose( Handle ) );

#endif
    Handle = nullptr;
}

Lumen::Bool Lumen::HAL::FPlatformDynamicLibrary::IsValid () const noexcept
{
    return Handle != nullptr;
}
