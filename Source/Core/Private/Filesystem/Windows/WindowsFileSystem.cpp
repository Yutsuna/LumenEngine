/**
 * @file WindowsFileSystem.cpp
 * @brief Windows platform file system enumeration and default instance.
 */

#include <Filesystem/Windows/WindowsPlatformFileSystem.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

    #include <Filesystem/Directory.hpp>
    #include <Filesystem/Windows/WindowsPlatformFileHelpers.hpp>

extern "C"
{
    #include <wchar.h>
}

/**
 * Public
 */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::Internal::PlatformEnumerateEntries (
    const FPath &InPath, const Bool bRecursive, const TFunction<Bool( const FPath &, Bool )> &InCallback )
{
    const FPath SearchPattern = InPath / "*";
    WIN32_FIND_DATAW FindData;
    HANDLE Handle = ::FindFirstFileW( Internal::Utf8ToWide( SearchPattern.ToString() ).c_str(), &FindData );
    if ( Handle == INVALID_HANDLE_VALUE )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }

    do
    {
        if ( wcscmp( FindData.cFileName, L"." ) == 0 or wcscmp( FindData.cFileName, L".." ) == 0 )
        {
            continue;
        }

        const Bool bIsDir     = ( FindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0;
        const FPath EntryPath = InPath / FStringView( Internal::WideToUtf8( FindData.cFileName ) );

        if ( not InCallback( EntryPath, bIsDir ) )
        {
            break;
        }

        if ( bIsDir and bRecursive )
        {
            const auto Res = PlatformEnumerateEntries( EntryPath, true, InCallback );
            if ( not Res )
            {
                ::FindClose( Handle );
                return Res;
            }
        }
    } while ( ::FindNextFileW( Handle, &FindData ) != 0 );

    ::FindClose( Handle );
    return {};
}

/* */

Lumen::Filesystem::IFileSystem &Lumen::Filesystem::GetDefaultFileSystem () noexcept
{
    static FPlatformFileSystem Instance;
    return Instance;
}

#endif
