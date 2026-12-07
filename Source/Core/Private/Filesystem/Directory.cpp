/**
 * @file Directory.cpp
 * @brief Monadic FDirectory helper implementations.
 */

#include <Filesystem/Directory.hpp>
#include <Filesystem/IFileSystem.hpp>

/**
 * Public
 */

/* */

Lumen::Bool Lumen::Filesystem::FDirectory::Exists ( const FPath &InPath ) noexcept
{
    return GetDefaultFileSystem().DirectoryExists( InPath );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FDirectory::Create ( const FPath &InPath ) noexcept
{
    return GetDefaultFileSystem().CreateDirectory( InPath );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FDirectory::CreateDirectories ( const FPath &InPath ) noexcept
{
    return GetDefaultFileSystem().CreateDirectories( InPath );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FDirectory::Delete ( const FPath &InPath,
                                                                                              const Bool bRecursive ) noexcept
{
    return GetDefaultFileSystem().DeleteDirectory( InPath, bRecursive );
}
