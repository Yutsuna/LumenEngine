/**
 * @file ConsoleLogSink.cpp
 * @brief Log sink feeding the console.
 */

#include <Console/ConsoleLogSink.hpp>

#include <Meta/Reflection.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/**
 * @brief The length of InText without a trailing UTF-8 sequence that its cut left incomplete.
 */
Lumen::USize CompleteLength ( const Lumen::FStringView InText ) noexcept
{
    Lumen::USize Start = InText.size();

    /** NOTE: A continuation byte (10xxxxxx) belongs to the sequence opened by the lead byte before it. */
    while ( Start > 0ULL and ( static_cast<Lumen::UInt8>( InText[Start - 1ULL] ) & 0xC0U ) == 0x80U )
    {
        --Start;
    }
    if ( Start == 0ULL )
    {
        return InText.size();
    }

    const Lumen::UInt8 Lead      = static_cast<Lumen::UInt8>( InText[Start - 1ULL] );
    const Lumen::USize Expected  = Lead >= 0xF0U ? 4ULL : Lead >= 0xE0U ? 3ULL : Lead >= 0xC0U ? 2ULL : 1ULL;
    const Lumen::USize Available = InText.size() - ( Start - 1ULL );
    return Available < Expected ? Start - 1ULL : InText.size();
}

} // namespace

/**
 * Public
 */

Lumen::FStringView Lumen::DevConsole::FConsoleLogLine::GetText () const noexcept
{
    return { Text.data(), Length };
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleLogSink::Initialize ( const USize InCapacity ) noexcept
{
    return InCapacity > 0ULL and static_cast<Bool>( Queue.Initialize( InCapacity ) );
}

/* */

void Lumen::DevConsole::FConsoleLogSink::Receive ( const FLogMessage &InMessage ) noexcept
{
    FConsoleLogLine Line;

    /**
     * INFO: format_to_n writes at most the capacity and returns the length the whole text needs.
     */
    const auto Written = std::format_to_n( Line.Text.data(), static_cast<std::ptrdiff_t>( FConsoleLogLine::Capacity ),
                                           "[{:.4f}] {}: {}: {}", InMessage.Timestamp, InMessage.Category.CategoryName,
                                           Meta::EnumName( InMessage.Verbosity ), InMessage.Message );
    const USize Needed = static_cast<USize>( Written.size );
    if ( Needed <= FConsoleLogLine::Capacity )
    {
        Line.Length = static_cast<UInt16>( Needed );
    }
    else
    {
        Line.Length = static_cast<UInt16>( CompleteLength( FStringView( Line.Text.data(), FConsoleLogLine::Capacity ) ) );
    }

    if ( not Queue.Push( Line ) )
    {
        Dropped.fetch_add( 1ULL, std::memory_order_relaxed );
    }
}

/* */

Lumen::TOptional<Lumen::DevConsole::FConsoleLogLine> Lumen::DevConsole::FConsoleLogSink::Pop () noexcept
{
    return Queue.Pop();
}

/* */

Lumen::UInt64 Lumen::DevConsole::FConsoleLogSink::TakeDroppedCount () noexcept
{
    return Dropped.exchange( 0ULL, std::memory_order_relaxed );
}
