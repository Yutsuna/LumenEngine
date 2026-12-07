/**
 * @file MemoryFileHandle.cpp
 * @brief Implementation of FMemoryFileHandle.
 */

#include <Filesystem/MemoryFileHandle.hpp>

#include <cstring>

/**
 * Public
 */

Lumen::Filesystem::FMemoryFileHandle::FMemoryFileHandle ( TVector<Byte> InData ) noexcept : Data( std::move( InData ) )
{
    /* */
}

/* */

Lumen::TExpected<Lumen::USize, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FMemoryFileHandle::Read ( const TSpan<Byte> OutBuffer ) noexcept
{
    if ( Cursor >= Data.size() or OutBuffer.empty() )
    {
        return 0UL;
    }
    const USize Available = Data.size() - Cursor;
    const USize Count     = OutBuffer.size() < Available ? OutBuffer.size() : Available;

    std::memcpy( OutBuffer.data(), Data.data() + Cursor, Count );
    Cursor += Count;
    return Count;
}

/* */

Lumen::TExpected<Lumen::USize, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FMemoryFileHandle::Write ( const TSpan<const Byte> InBuffer ) noexcept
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

/* */

Lumen::TExpected<Lumen::Int64, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FMemoryFileHandle::Seek ( const Int64 InOffset, const ESeekOrigin InOrigin ) noexcept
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

    if ( Target < 0 ) [[unlikely]]
    {
        return MakeUnexpected( EFileError::IoError );
    }

    Cursor = static_cast<USize>( Target );
    return Target;
}

/* */

Lumen::Int64 Lumen::Filesystem::FMemoryFileHandle::Tell () const noexcept
{
    return static_cast<Int64>( Cursor );
}

Lumen::UInt64 Lumen::Filesystem::FMemoryFileHandle::Size () const noexcept
{
    return static_cast<UInt64>( Data.size() );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FMemoryFileHandle::Flush () noexcept
{
    return {};
}

/* */

Lumen::TSpan<const Lumen::Byte> Lumen::Filesystem::FMemoryFileHandle::Map () noexcept
{
    return { Data.data(), Data.size() };
}

/* */

void Lumen::Filesystem::FMemoryFileHandle::Unmap () noexcept
{
    /* */
}
