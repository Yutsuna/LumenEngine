/**
 * @file ConsoleHandles.cpp
 * @brief Console handle table.
 */

#include <Console/ConsoleHandles.hpp>

#include <Algo/ForEach.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief Reads a run of decimal digits from the front of InOutText; empty on none or overflow. */
Lumen::TOptional<Lumen::UInt32> ReadNumber ( Lumen::FStringView &InOutText ) noexcept
{
    Lumen::UInt64 Value           = 0ULL;
    Lumen::USize Length           = 0ULL;
    constexpr Lumen::UInt64 Limit = 0xFFFFFFFFULL;

    while ( Length < InOutText.size() and InOutText[Length] >= '0' and InOutText[Length] <= '9' )
    {
        Value = ( Value * 10ULL ) + static_cast<Lumen::UInt64>( InOutText[Length] - '0' );
        if ( Value > Limit )
        {
            return {};
        }
        ++Length;
    }
    if ( Length == 0ULL )
    {
        return {};
    }
    InOutText.remove_prefix( Length );
    return Lumen::TOptional<Lumen::UInt32>( static_cast<Lumen::UInt32>( Value ) );
}

} // namespace

/**
 * Public
 */

Lumen::FString Lumen::DevConsole::FConsoleHandleTable::Stash ( Script::FValue &InOutValue ) noexcept
{
    if ( InOutValue.Kind == Parser::EValueKind::Opaque )
    {
        const FString Name = MakeName( Objects.Acquire( InOutValue ) );
        InOutValue         = Script::FValue::MakeString( Name );
        return Name;
    }

    Algo::ForEach( InOutValue.Items, [this] ( Script::FValue &InItem )
    {
        static_cast<void>( Stash( InItem ) );
    } );
    return {};
}

/* */

void Lumen::DevConsole::FConsoleHandleTable::Resolve ( Script::FValue &InOutValue ) const noexcept
{
    if ( InOutValue.Kind == Parser::EValueKind::String )
    {
        const TOptional<FSlotHandle> Handle = ParseName( InOutValue.Text );
        if ( Handle )
        {
            const TOptional<const Script::FValue *> Object = Objects.Get( *Handle );
            if ( Object )
            {
                InOutValue = **Object;
            }
        }
        return;
    }

    Algo::ForEach( InOutValue.Items, [this] ( Script::FValue &InItem )
    {
        Resolve( InItem );
    } );
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleHandleTable::Release ( const FStringView InName ) noexcept
{
    const TOptional<FSlotHandle> Handle = ParseName( InName );
    return Handle and Objects.Release( *Handle );
}

/* */

Lumen::USize Lumen::DevConsole::FConsoleHandleTable::GetCount () const noexcept
{
    return Objects.GetSize();
}

/* */

void Lumen::DevConsole::FConsoleHandleTable::Clear () noexcept
{
    Objects.Clear();
}

/* */

Lumen::FString Lumen::DevConsole::FConsoleHandleTable::MakeName ( const FSlotHandle InHandle ) noexcept
{
    return InHandle.Generation == 1U ? std::format( "#{}", InHandle.Index + 1U )
                                     : std::format( "#{}.{}", InHandle.Index + 1U, InHandle.Generation );
}

/* */

Lumen::TOptional<Lumen::FSlotHandle> Lumen::DevConsole::FConsoleHandleTable::ParseName ( FStringView InName ) noexcept
{
    if ( not InName.starts_with( '#' ) )
    {
        return {};
    }
    InName.remove_prefix( 1ULL );

    const TOptional<UInt32> Slot = ReadNumber( InName );
    if ( not Slot or *Slot == 0U )
    {
        return {};
    }

    UInt32 Generation = 1U;
    if ( InName.starts_with( '.' ) )
    {
        InName.remove_prefix( 1ULL );
        const TOptional<UInt32> Parsed = ReadNumber( InName );
        if ( not Parsed )
        {
            return {};
        }
        Generation = *Parsed;
    }
    return InName.empty() ? TOptional<FSlotHandle>( FSlotHandle{ .Index = *Slot - 1U, .Generation = Generation } )
                          : TOptional<FSlotHandle>{};
}
