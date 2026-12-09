/**
 * @file RHICommandStream.cpp
 * @brief Implements chunked aligned command storage.
 */

#include <RHI/Commands/RHICommandStream.hpp>
#include <RHI/Utilities/RHIAlignment.hpp>
#include <RHI/Utilities/RHICheckedMath.hpp>

#include <Algo/ForEach.hpp>

#include <cstring>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 CommandMagic = 0x52434844U;

inline Lumen::RHI::FRHIError StreamError ( Lumen::FStringView InMessage ) noexcept
{
    return { Lumen::RHI::ERHIErrorCode::CorruptedData, Lumen::RHI::ERHIErrorCondition::Command, InMessage };
}

} // namespace

/**
 * Public
 */

Lumen::RHI::FRHICommandStream::FRHICommandStream ( const USize InChunkCapacity ) noexcept
    : ChunkCapacity( InChunkCapacity < 256U ? 256U : InChunkCapacity )
{
    /* */
}

Lumen::RHI::FRHIExpected Lumen::RHI::FRHICommandStream::WritePayload ( const UInt32 InOpcode,
                                                                       const TSpan<const Byte> InPayload ) noexcept
{
    const TOptional<UInt32> PayloadSize = RHICheckedCast<UInt32>( InPayload.size() );

    if ( not PayloadSize )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidCommand( "Command payload is too large" ) );
    }
    if ( Chunks.empty() )
    {
        Chunks.emplace_back();
        CurrentChunk = 0U;
    }

    const USize CurrentChunkSize         = Chunks[CurrentChunk].size();
    const TOptional<USize> AlignedOffset = RHIAlignUp( CurrentChunkSize, alignof( FHeader ) );
    const TOptional<USize> Required =
        AlignedOffset.AndThen( [CurrentChunkSize, &InPayload] ( const USize InAlignedOffset ) noexcept
    {
        return RHICheckedAdd( InAlignedOffset - CurrentChunkSize + sizeof( FHeader ), InPayload.size() );
    } );

    if ( not Required )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidArgument( ERHIErrorCondition::Command, "Command payload is too large" ) );
    }

    const Bool bSwitchChunk = CurrentChunkSize > ChunkCapacity or *Required > ChunkCapacity - CurrentChunkSize;
    if ( bSwitchChunk )
    {
        ++CurrentChunk;
        if ( CurrentChunk == Chunks.size() )
        {
            Chunks.emplace_back();
        }
    }

    TVector<Byte> &Chunk                         = Chunks[CurrentChunk];
    const TOptional<USize> SelectedAlignedOffset = bSwitchChunk ? RHIAlignUp( Chunk.size(), alignof( FHeader ) ) : AlignedOffset;
    if ( not SelectedAlignedOffset )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidArgument( ERHIErrorCondition::Command, "Command payload is too large" ) );
    }
    const USize Offset = *SelectedAlignedOffset;
    Chunk.resize( Offset + sizeof( FHeader ) + InPayload.size() );
    const FHeader Header{ .Magic = CommandMagic, .Opcode = InOpcode, .PayloadSize = *PayloadSize, .Reserved = 0U };

    std::memcpy( Chunk.data() + Offset, std::addressof( Header ), sizeof( Header ) );
    if ( not InPayload.empty() )
    {
        std::memcpy( Chunk.data() + Offset + sizeof( Header ), InPayload.data(), InPayload.size() );
    }

    Records.push_back( { CurrentChunk, Offset, *PayloadSize } );
    return {};
}

Lumen::TExpected<Lumen::RHI::FRHICommandView, Lumen::RHI::FRHIError>
Lumen::RHI::FRHICommandStream::Read ( const USize InIndex ) const noexcept
{
    if ( InIndex >= Records.size() )
    {
        return MakeUnexpected<FRHIError>( StreamError( "Command index is outside the stream" ) );
    }

    const FRecord &Record = Records[InIndex];
    if ( Record.ChunkIndex >= Chunks.size() )
    {
        return MakeUnexpected<FRHIError>( StreamError( "Command chunk is invalid" ) );
    }

    const TVector<Byte> &Chunk        = Chunks[Record.ChunkIndex];
    const TOptional<USize> PayloadEnd = RHICheckedAdd( Record.Offset, sizeof( FHeader ) )
                                            .AndThen( [&Record] ( const USize InHeaderEnd ) noexcept
    {
        return RHICheckedAdd( InHeaderEnd, static_cast<USize>( Record.PayloadSize ) );
    } );

    if ( not PayloadEnd or *PayloadEnd > Chunk.size() or Record.Offset % alignof( FHeader ) != 0U )
    {
        return MakeUnexpected<FRHIError>( StreamError( "Command range is truncated or misaligned" ) );
    }

    FHeader Header{};

    std::memcpy( std::addressof( Header ), Chunk.data() + Record.Offset, sizeof( Header ) );
    if ( Header.Magic != CommandMagic or Header.Reserved != 0U or Header.PayloadSize != Record.PayloadSize )
    {
        return MakeUnexpected<FRHIError>( StreamError( "Command header is corrupted" ) );
    }
    return FRHICommandView{ .Opcode  = Header.Opcode,
                            .Payload = TSpan<const Byte>( Chunk.data() + Record.Offset + sizeof( FHeader ),
                                                          static_cast<USize>( Header.PayloadSize ) ) };
}

void Lumen::RHI::FRHICommandStream::Retain ( TSharedPtr<IRHIObject> InObject ) noexcept
{
    if ( InObject )
    {
        RetainedObjects.push_back( std::move( InObject ) );
    }
}

void Lumen::RHI::FRHICommandStream::Clear () noexcept
{
    Algo::ForEach( Chunks, [] ( TVector<Byte> &Chunk )
    {
        Chunk.clear();
    } );
    CurrentChunk = 0U;
    Records.clear();
    RetainedObjects.clear();
}

Lumen::USize Lumen::RHI::FRHICommandStream::GetCommandCount () const noexcept
{
    return Records.size();
}

Lumen::USize Lumen::RHI::FRHICommandStream::GetChunkCount () const noexcept
{
    return Chunks.size();
}

Lumen::USize Lumen::RHI::FRHICommandStream::GetRetainedCount () const noexcept
{
    return RetainedObjects.size();
}
