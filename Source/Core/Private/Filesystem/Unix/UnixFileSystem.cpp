/**
 * @file UnixFileSystem.cpp
 * @brief Unix platform file system enumeration and default instance.
 */

#include <Filesystem/Unix/UnixPlatformFileSystem.hpp>

#if defined( LUMEN_PLATFORM_UNIX )

    #include <Filesystem/Directory.hpp>
    #include <Filesystem/Unix/UnixPlatformFileHelpers.hpp>

extern "C"
{
    #include <cerrno>
    #include <dirent.h>
}

/**
 * Public
 */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::Internal::PlatformEnumerateEntries (
    const FPath &InPath, const Bool bRecursive, const TFunction<Bool( const FPath &, Bool )> &InCallback )
{
    DIR *Dir = ::opendir( InPath.ToCString() );
    if ( Dir == nullptr )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }

    while ( const dirent *Entry = ::readdir( Dir ) )
    {
        const AnsiChar *Name = Entry->d_name;
        if ( Name[0] == '.' and ( Name[1] == '\0' or ( Name[1] == '.' and Name[2] == '\0' ) ) )
        {
            continue;
        }

        const FPath EntryPath = InPath / FStringView( Name );
        const Bool bIsDir     = ( Entry->d_type == DT_DIR );

        if ( not InCallback( EntryPath, bIsDir ) )
        {
            break;
        }

        if ( bIsDir and bRecursive )
        {
            const auto Res = PlatformEnumerateEntries( EntryPath, true, InCallback );
            if ( not Res )
            {
                ::closedir( Dir );
                return Res;
            }
        }
    }

    ::closedir( Dir );
    return {};
}

/* */

Lumen::Filesystem::IFileSystem &Lumen::Filesystem::GetDefaultFileSystem () noexcept
{
    static FPlatformFileSystem Instance;
    return Instance;
}

#endif
