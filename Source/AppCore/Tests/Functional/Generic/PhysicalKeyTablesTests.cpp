/**
 * @file PhysicalKeyTablesTests.cpp
 * @brief Coverage of the hardware scan code translations.
 */

#include <Generic/PhysicalKeyTables.hpp>
#include <Tests/UnitTest.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>

namespace Lumen
{

namespace
{

    LUMEN_TEST( PhysicalKeyTables, TranslatesSetOneScanCodesByPosition )
    {
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0x29U, false ), EKeys::GraveAccent );
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0x10U, false ), EKeys::Q );
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0x1CU, false ), EKeys::Enter );
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0x1CU, true ), EKeys::NumPadEnter );
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0x48U, false ), EKeys::NumPad8 );
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0x48U, true ), EKeys::Up );
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0x45U, false ), EKeys::Pause );
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0x45U, true ), EKeys::NumLock );
    }

    LUMEN_TEST( PhysicalKeyTables, UnmappedCodesAreUnknown )
    {
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0U, false ), EKeys::Unknown );
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0x7FU, false ), EKeys::Unknown );
        LUMEN_CHECK_EQ( TranslateSetOneScanCode( 0xE01CU, false ), EKeys::Unknown );
        LUMEN_CHECK_EQ( TranslateUsbScancode( 0U ), EKeys::Unknown );
        LUMEN_CHECK_EQ( TranslateUsbScancode( 9999U ), EKeys::Unknown );
    }

    LUMEN_TEST( PhysicalKeyTables, EveryRowRoundTripsUnderBothSchemes )
    {
        Algo::ForEach( GetPhysicalKeyTable(), [] ( const FPhysicalKeyRow &InRow )
        {
            if ( InRow.SetOne != 0U )
            {
                const Bool bExtended = ( InRow.SetOne & ExtendedScanCodePrefix ) != 0U;
                LUMEN_CHECK_EQ( TranslateSetOneScanCode( InRow.SetOne & 0xFFU, bExtended ), InRow.Key );
            }
            if ( InRow.Usb != 0U )
            {
                LUMEN_CHECK_EQ( TranslateUsbScancode( InRow.Usb ), InRow.Key );
            }
        } );
    }

    LUMEN_TEST( PhysicalKeyTables, NoHardwareCodeIsListedTwice )
    {
        const TSpan<const FPhysicalKeyRow> Rows = GetPhysicalKeyTable();

        Algo::ForEach( Rows, [Rows] ( const FPhysicalKeyRow &InRow )
        {
            const auto IsRedeclared = [&InRow] ( const FPhysicalKeyRow &InOther ) noexcept -> Bool
            {
                return &InOther != &InRow and ( ( InRow.SetOne != 0U and InOther.SetOne == InRow.SetOne ) or
                                                ( InRow.Usb != 0U and InOther.Usb == InRow.Usb ) );
            };
            LUMEN_CHECK_FALSE( Algo::AnyOf( Rows, IsRedeclared ) );
        } );
    }

} // namespace

} // namespace Lumen
