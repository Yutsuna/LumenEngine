/**
 * @file ConsoleLogSink.cpp
 * @brief Log sink feeding the console.
 */

#include <Console/ConsoleLogSink.hpp>

#include <Meta/Reflection.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/**
 * @brief The length of InText up to the last complete UTF-8 code point, dropping a truncated tail.
 */
Lumen::USize CompleteLength ( const Lumen::FStringView InText ) noexcept
{
    Lumen::USize Offset   = 0ULL;
    Lumen::USize Complete = 0ULL;
    while ( Offset < InText.size() )
    {
        if ( Lumen::DecodeUTF8( InText, Offset ) )
        {
            Complete = Offset;
        }
    }
    return Complete;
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
    if ( Queue.IsInitialized() )
    {
        return Queue.GetCapacity() == InCapacity;
    }
    return InCapacity > 0ULL and static_cast<Bool>( Queue.Initialize( InCapacity ) );
}

/* */

void Lumen::DevConsole::FConsoleLogSink::Receive ( const FLogMessage &InMessage ) noexcept
{
    FConsoleLogLine Line;

    /**
     * INFO: format_to_n writes at most the capacity and returns the length the whole text needs.
     */
    const auto Written = std::format_to_n( Line.Text.data(), static_cast<ISize>( FConsoleLogLine::Capacity ),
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
