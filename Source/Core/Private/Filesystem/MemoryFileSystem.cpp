/**
 * @file MemoryFileSystem.cpp
 * @brief Implements the in-memory IFileSystem.
 */

#include <cstring>

#include <Filesystem/MemoryFileHandle.hpp>
#include <Filesystem/MemoryFileSystem.hpp>
#include <HAL/LockGuard.hpp>

/**
 * Private
 */

namespace
{

Lumen::TVector<Lumen::Byte> ToBytes ( const Lumen::FStringView InContent ) noexcept
{
    Lumen::TVector<Lumen::Byte> Result;
    Result.resize( InContent.size() );
    if ( not InContent.empty() )
    {
        std::memcpy( Result.data(), InContent.data(), InContent.size() );
    }
    return Result;
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FMemoryFileSystem::AddFile ( const FStringView InPath, const FStringView InContent ) noexcept
{
    const HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    Files.insert_or_assign( FPath( InPath ).ToString(), FEntry{ .Data = ToBytes( InContent ), .LastModified = 0ULL } );
    return {};
}

/* */

Lumen::TExpected<Lumen::TUniquePtr<Lumen::Filesystem::IFileHandle>, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FMemoryFileSystem::OpenFile ( const FPath &InPath,
                                                 const EFileAccess LUMEN_UNUSED InAccess,
                                                 const EFileMode LUMEN_UNUSED InMode ) noexcept
{
    const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    const auto Found = Files.find( InPath.ToString() );

    if ( Found == Files.end() )
    {
        return MakeUnexpected( EFileError::NotFound );
    }
    return TUniquePtr<IFileHandle>( MakeUnique<FMemoryFileHandle>( Found->second.Data ) );
}

/* */

Lumen::Bool Lumen::Filesystem::FMemoryFileSystem::FileExists ( const FPath &InPath ) const noexcept
{
    const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    return Files.contains( InPath.ToString() );
}

/* */

Lumen::Bool Lumen::Filesystem::FMemoryFileSystem::DirectoryExists ( const FPath LUMEN_UNUSED &InPath ) const noexcept
{
    return false;
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FMemoryFileSystem::DeleteFile ( const FPath &InPath ) noexcept
{
    const HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    return Files.erase( InPath.ToString() ) > 0U ? TExpected<void, EFileError>() : MakeUnexpected( EFileError::NotFound );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FMemoryFileSystem::DeleteDirectory ( const FPath LUMEN_UNUSED &InPath,
                                                        const Bool LUMEN_UNUSED bRecursive ) noexcept
{
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FMemoryFileSystem::CreateDirectory ( const FPath LUMEN_UNUSED &InPath ) noexcept
{
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FMemoryFileSystem::CreateDirectories ( const FPath LUMEN_UNUSED &InPath ) noexcept
{
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FMemoryFileSystem::CopyFile (
    const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept
{
    const HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    const auto Source = Files.find( InSource.ToString() );

    if ( Source == Files.end() )
    {
        return MakeUnexpected( EFileError::NotFound );
    }
    if ( not bOverwrite and Files.contains( InDestination.ToString() ) )
    {
        return MakeUnexpected( EFileError::AlreadyExists );
    }
    Files.insert_or_assign( InDestination.ToString(), Source->second );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FMemoryFileSystem::MoveFile (
    const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept
{
    const HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    const auto Source = Files.find( InSource.ToString() );

    if ( Source == Files.end() )
    {
        return MakeUnexpected( EFileError::NotFound );
    }
    if ( not bOverwrite and Files.contains( InDestination.ToString() ) )
    {
        return MakeUnexpected( EFileError::AlreadyExists );
    }
    Files.insert_or_assign( InDestination.ToString(), std::move( Source->second ) );
    Files.erase( Source );
    return {};
}

/* */

Lumen::TExpected<Lumen::Filesystem::FFileStat, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FMemoryFileSystem::GetStat ( const FPath &InPath ) const noexcept
{
    const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    const auto Found = Files.find( InPath.ToString() );

    if ( Found == Files.end() )
    {
        return MakeUnexpected( EFileError::NotFound );
    }
    FFileStat Stat;
    Stat.FileSize         = static_cast<UInt64>( Found->second.Data.size() );
    Stat.LastModifiedTime = Found->second.LastModified;
    Stat.bExists          = true;
    return Stat;
}
