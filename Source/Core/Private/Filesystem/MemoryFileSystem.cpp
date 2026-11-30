/**
 * @file MemoryFileSystem.cpp
 * @brief Implements the in-memory IFileSystem.
 */

#include <cstring>

#include <Filesystem/MemoryFileSystem.hpp>
#include <HAL/LockGuard.hpp>

namespace Lumen
{

namespace Filesystem
{

    namespace
    {

        /** @brief Read/write handle over a snapshot of one in-memory file. */
        class FMemoryFileHandle final : public IFileHandle
        {
        public:

            explicit FMemoryFileHandle ( TVector<Byte> InData ) noexcept : Data( std::move( InData ) )
            {
            }

            [[nodiscard]] TExpected<USize, EFileError> Read ( const TSpan<Byte> OutBuffer ) noexcept override
            {
                if ( Cursor >= Data.size() or OutBuffer.empty() )
                {
                    return USize( 0U );
                }
                const USize Available = Data.size() - Cursor;
                const USize Count     = OutBuffer.size() < Available ? OutBuffer.size() : Available;
                std::memcpy( OutBuffer.data(), Data.data() + Cursor, Count );
                Cursor += Count;
                return Count;
            }

            [[nodiscard]] TExpected<USize, EFileError> Write ( const TSpan<const Byte> InBuffer ) noexcept override
            {
                if ( Cursor + InBuffer.size() > Data.size() )
                {
                    Data.resize( Cursor + InBuffer.size() );
                }
                if ( not InBuffer.empty() )
                {
                    std::memcpy( Data.data() + Cursor, InBuffer.data(), InBuffer.size() );
                }
                Cursor += InBuffer.size();
                return InBuffer.size();
            }

            [[nodiscard]] TExpected<Int64, EFileError> Seek ( const Int64 InOffset, const ESeekOrigin InOrigin ) noexcept override
            {
                Int64 Target = 0;
                if ( InOrigin == ESeekOrigin::Begin )
                {
                    Target = InOffset;
                }
                else if ( InOrigin == ESeekOrigin::Current )
                {
                    Target = static_cast<Int64>( Cursor ) + InOffset;
                }
                else
                {
                    Target = static_cast<Int64>( Data.size() ) + InOffset;
                }
                if ( Target < 0 )
                {
                    return MakeUnexpected( EFileError::IoError );
                }
                Cursor = static_cast<USize>( Target );
                return Target;
            }

            [[nodiscard]] Int64 Tell () const noexcept override
            {
                return static_cast<Int64>( Cursor );
            }

            [[nodiscard]] UInt64 Size () const noexcept override
            {
                return static_cast<UInt64>( Data.size() );
            }

            TExpected<void, EFileError> Flush () noexcept override
            {
                return {};
            }

            [[nodiscard]] TSpan<const Byte> Map () noexcept override
            {
                return TSpan<const Byte>( Data.data(), Data.size() );
            }

            void Unmap () noexcept override
            {
            }

        private:

            TVector<Byte> Data;
            USize Cursor = 0U;
        };

        TVector<Byte> ToBytes ( const FStringView InContent ) noexcept
        {
            TVector<Byte> Result;
            Result.resize( InContent.size() );
            if ( not InContent.empty() )
            {
                std::memcpy( Result.data(), InContent.data(), InContent.size() );
            }
            return Result;
        }

    } // namespace

    TExpected<void, EFileError> FMemoryFileSystem::AddFile ( const FStringView InPath, const FStringView InContent ) noexcept
    {
        HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
        Files.insert_or_assign( FPath( InPath ).ToString(), FEntry{ ToBytes( InContent ), 0ULL } );
        return {};
    }

    TExpected<TUniquePtr<IFileHandle>, EFileError>
    FMemoryFileSystem::OpenFile ( const FPath &InPath, const EFileAccess, const EFileMode ) noexcept
    {
        HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
        const auto Found = Files.find( InPath.ToString() );
        if ( Found == Files.end() )
        {
            return MakeUnexpected( EFileError::NotFound );
        }
        return TUniquePtr<IFileHandle>( MakeUnique<FMemoryFileHandle>( Found->second.Data ) );
    }

    Bool FMemoryFileSystem::FileExists ( const FPath &InPath ) const noexcept
    {
        HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
        return Files.contains( InPath.ToString() );
    }

    Bool FMemoryFileSystem::DirectoryExists ( const FPath & ) const noexcept
    {
        return false;
    }

    TExpected<void, EFileError> FMemoryFileSystem::DeleteFile ( const FPath &InPath ) noexcept
    {
        HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
        return Files.erase( InPath.ToString() ) > 0U ? TExpected<void, EFileError>() : MakeUnexpected( EFileError::NotFound );
    }

    TExpected<void, EFileError> FMemoryFileSystem::DeleteDirectory ( const FPath &, const Bool ) noexcept
    {
        return {};
    }

    TExpected<void, EFileError> FMemoryFileSystem::CreateDirectory ( const FPath & ) noexcept
    {
        return {};
    }

    TExpected<void, EFileError> FMemoryFileSystem::CreateDirectories ( const FPath & ) noexcept
    {
        return {};
    }

    TExpected<void, EFileError>
    FMemoryFileSystem::CopyFile ( const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept
    {
        HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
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

    TExpected<void, EFileError>
    FMemoryFileSystem::MoveFile ( const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept
    {
        HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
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

    TExpected<FFileStat, EFileError> FMemoryFileSystem::GetStat ( const FPath &InPath ) const noexcept
    {
        HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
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

} // namespace Filesystem

} // namespace Lumen
