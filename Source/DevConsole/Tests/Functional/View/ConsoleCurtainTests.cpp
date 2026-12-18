/**
 * @file ConsoleCurtainTests.cpp
 * @brief The drop-down motion of the console.
 */

#include <View/ConsoleCurtain.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( FConsoleCurtain_Motion, TravelsDownThenUpAndRests )
{
    DevConsole::FConsoleCurtain Curtain;
    LUMEN_CHECK_TRUE( Curtain.IsHidden() );
    LUMEN_CHECK_FALSE( Curtain.Advance( 1.0 ) );

    Curtain.Open();
    LUMEN_CHECK_TRUE( Curtain.IsOpen() );
    LUMEN_CHECK_FALSE( Curtain.IsHidden() );
    LUMEN_CHECK_TRUE( Curtain.Advance( 0.06 ) );
    LUMEN_CHECK_TRUE( Curtain.GetOpening() > 0.4F and Curtain.GetOpening() < 0.6F );
    LUMEN_CHECK_TRUE( Curtain.Advance( 1.0 ) );
    LUMEN_CHECK_EQ( Curtain.GetOpening(), 1.0F );
    LUMEN_CHECK_FALSE( Curtain.Advance( 1.0 ) );

    Curtain.Close();
    LUMEN_CHECK_FALSE( Curtain.IsOpen() );
    LUMEN_CHECK_FALSE( Curtain.IsHidden() );
    LUMEN_CHECK_TRUE( Curtain.Advance( 1.0 ) );
    LUMEN_CHECK_TRUE( Curtain.IsHidden() );
}

} // namespace Lumen
