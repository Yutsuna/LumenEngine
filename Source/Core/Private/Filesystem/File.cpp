/**
 * @file File.cpp
 * @brief Monadic FFile helper implementations.
 */

#include <Filesystem/File.hpp>
#include <Filesystem/IFileSystem.hpp>

#include <Templates/Expected.hpp>

#include <cstring>
#include <limits>

/**
 * Anonymous namespace helpers
 */

namespace
{

/* */

/**
 * INFO: Returns a non-owning byte view over the content of a string view.
 */

Lumen::TSpan<const Lumen::Byte> AsByteSpan ( const Lumen::FStringView InContent ) noexcept
{
    return { reinterpret_cast<const Lumen::Byte *>( InContent.data() ), InContent.size() };
}

/* */

/**
 * INFO: Writes the whole span to the handle, handling partial writes.
 */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> WriteAll ( Lumen::Filesystem::IFileHandle &Handle,
                                                                 const Lumen::TSpan<const Lumen::Byte> InData )
{
    Lumen::USize TotalWritten = 0U;

    while ( TotalWritten < InData.size() )
    {
        /**
         * INFO: Writes a subspan of the bytes to the file.
         */

        LUMEN_EXPECT( Written, Handle.Write( InData.subspan( TotalWritten ) ) );
        if ( Written == 0U ) [[unlikely]]
        {
            return Lumen::MakeUnexpected( Lumen::Filesystem::EFileError::DiskFull );
        }

        TotalWritten += Written;
    }

    return Handle.Flush();
}

/* */

/**
 * INFO: Reads the whole handle into the buffer, shrinking it to the actual read size.
 */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> ReadAll ( Lumen::Filesystem::IFileHandle &Handle,
                                                                Lumen::TVector<Lumen::Byte> &OutBuffer )
{
    Lumen::USize TotalRead = 0U;

    while ( TotalRead < OutBuffer.size() )
    {
        /**
         * INFO: Reads a subspan of the buffer from the file.
         */

        LUMEN_EXPECT( BytesRead,
                      Handle.Read( Lumen::TSpan<Lumen::Byte>( OutBuffer.data() + TotalRead, OutBuffer.size() - TotalRead ) ) );
        if ( BytesRead == 0U )
        {
            break;
        }

        TotalRead += BytesRead;
    }

    OutBuffer.resize( TotalRead );
    return {};
}

/* */

/**
 * INFO: Opens the file for writing and writes the whole span to it.
 */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> OpenAndWriteAll ( Lumen::Filesystem::IFileSystem &InFileSystem,
                                                                        const Lumen::Filesystem::FPath &InPath,
                                                                        const Lumen::TSpan<const Lumen::Byte> InData ) noexcept
{
    return InFileSystem.OpenFile( InPath, Lumen::Filesystem::EFileAccess::Write, Lumen::Filesystem::EFileMode::CreateAlways )
        .AndThen( [InData] ( Lumen::TUniquePtr<Lumen::Filesystem::IFileHandle> Handle )
    {
        return WriteAll( *Handle, InData );
    } );
}

/* */

/**
 * INFO: Opens the file for reading and reads all of its bytes.
 */

Lumen::TExpected<Lumen::TVector<Lumen::Byte>, Lumen::Filesystem::EFileError>
OpenAndReadAll ( Lumen::Filesystem::IFileSystem &InFileSystem, const Lumen::Filesystem::FPath &InPath )
{
    return InFileSystem.OpenFile( InPath, Lumen::Filesystem::EFileAccess::Read, Lumen::Filesystem::EFileMode::OpenExisting )
        .AndThen( [] ( Lumen::TUniquePtr<Lumen::Filesystem::IFileHandle> Handle )
                      -> Lumen::TExpected<Lumen::TVector<Lumen::Byte>, Lumen::Filesystem::EFileError>
    {
        /**
         * INFO: Fast path: zero-copy memory map if available
         */

        const Lumen::TSpan<const Lumen::Byte> MappedSpan = Handle->Map();
        if ( not MappedSpan.empty() )
        {
            Lumen::TVector<Lumen::Byte> Buffer;
            Buffer.resize( MappedSpan.size() );
            std::memcpy( Buffer.data(), MappedSpan.data(), MappedSpan.size() );
            Handle->Unmap();
            return Buffer;
        }

        /**
         * INFO: Allocates a buffer to hold the bytes of the file.
         */

        const Lumen::UInt64 FileSize = Handle->Size();
        if ( FileSize > static_cast<Lumen::UInt64>( std::numeric_limits<Lumen::USize>::max() ) ) [[unlikely]]
        {
            return Lumen::MakeUnexpected( Lumen::Filesystem::EFileError::PathTooLong );
        }

        Lumen::TVector<Lumen::Byte> Buffer;
        Buffer.resize( static_cast<Lumen::USize>( FileSize ) );

        /**
         * INFO: Reads the file into the buffer.
         */

        LUMEN_EXPECT( Result, ReadAll( *Handle, Buffer ) );
        return Buffer;
    } );
}

} // namespace

/**
 * Public
 */

/* */

Lumen::Bool Lumen::Filesystem::FFile::Exists ( const FPath &InPath ) noexcept
{
    return GetDefaultFileSystem().FileExists( InPath );
}

/* */

Lumen::TExpected<Lumen::TVector<Lumen::Byte>, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FFile::ReadAllBytes ( IFileSystem &InFileSystem, const FPath &InPath )
{
    return OpenAndReadAll( InFileSystem, InPath );
}

/* */

Lumen::TExpected<Lumen::FString, Lumen::Filesystem::EFileError> Lumen::Filesystem::FFile::ReadAllText ( const FPath &InPath )
{
    return ReadAllText( GetDefaultFileSystem(), InPath );
}

/* */

Lumen::TExpected<Lumen::TVector<Lumen::Byte>, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FFile::ReadAllBytes ( const FPath &InPath )
{
    return OpenAndReadAll( GetDefaultFileSystem(), InPath );
}

/* */

Lumen::TExpected<Lumen::FString, Lumen::Filesystem::EFileError> Lumen::Filesystem::FFile::ReadAllText ( IFileSystem &InFileSystem,
                                                                                                        const FPath &InPath )
{
    return OpenAndReadAll( InFileSystem, InPath )
        .Transform( [] ( const TVector<Byte> &Bytes ) -> FString
    {
        return FString{ reinterpret_cast<const AnsiChar *>( Bytes.data() ), Bytes.size() };
    } );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FFile::WriteAllBytes ( const FPath &InPath, const TSpan<const Byte> InData ) noexcept
{
    return OpenAndWriteAll( GetDefaultFileSystem(), InPath, InData );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FFile::WriteAllText ( const FPath &InPath, const FStringView InContent ) noexcept
{
    return OpenAndWriteAll( GetDefaultFileSystem(), InPath, AsByteSpan( InContent ) );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FFile::WriteAllText ( IFileSystem &InFileSystem, const FPath &InPath, const FStringView InContent ) noexcept
{
    return OpenAndWriteAll( InFileSystem, InPath, AsByteSpan( InContent ) );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FFile::Delete ( const FPath &InPath ) noexcept
{
    return GetDefaultFileSystem().DeleteFile( InPath );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FFile::Copy ( const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept
{
    return GetDefaultFileSystem().CopyFile( InSource, InDestination, bOverwrite );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FFile::Move ( const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept
{
    return GetDefaultFileSystem().MoveFile( InSource, InDestination, bOverwrite );
}

/* */

Lumen::TExpected<Lumen::UInt64, Lumen::Filesystem::EFileError> Lumen::Filesystem::FFile::GetSize ( const FPath &InPath ) noexcept
{
    return GetDefaultFileSystem().GetStat( InPath ).Transform( [] ( const FFileStat &Stat ) noexcept -> UInt64
    {
        return Stat.FileSize;
    } );
}
