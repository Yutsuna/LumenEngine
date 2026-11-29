/**
 * @file WindowTitle.cpp
 * @brief Implements Lumina window title formatting.
 */

#include <Presentation/WindowTitle.hpp>
#include <String/StringUtils.hpp>

/**
 * Public
 */

Lumen::FLuminaWindowTitle::FLuminaWindowTitle ( Launch::IWindowService *const InWindow ) noexcept : Window( InWindow )
{
    /* */
}

void Lumen::FLuminaWindowTitle::Update ( const UInt64 InSampleCount ) noexcept
{
    if ( Window == nullptr or ( LastSampleCount and *LastSampleCount == InSampleCount ) )
    {
        return;
    }

    AnsiChar Title[96] = "Lumina — Path Tracer | Samples: ";
    USize Offset       = 0;

    if ( not AppendCString( Title, Offset, sizeof( Title ), "Lumina — Path Tracer | Samples: " ) or
         not AppendUInt64( Title, Offset, sizeof( Title ), InSampleCount ) )
    {
        return;
    }

    LastSampleCount.Emplace( InSampleCount );
    Window->SetTitle( Title );
}
