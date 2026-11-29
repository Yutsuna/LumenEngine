/**
 * @file LaunchEngineModuleTests.cpp
 * @brief Functional tests for the kernel module base contract.
 */

#include <Engine/LaunchEngineModule.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{
    class FDefaultModule final : public Launch::IEngineModule
    {
    };
} // namespace

LUMEN_TEST( IEngineModule_Defaults, HasNoTraitsAndNoOpHooks )
{
    FDefaultModule Module;

    LUMEN_CHECK_EQ( Module.GetTraits(), Launch::EModuleTraits::None );
    LUMEN_CHECK_TRUE( Module.GetName() == "Unknown" );
    Module.FixedTick( 0.016 );
    Module.Tick( 0.016, 0.5 );
    LUMEN_CHECK_TRUE( true );
}

} // namespace Lumen
