/**
 * @file RuntimeModuleTests.cpp
 * @brief Runtime provider registration, headless policy and exit routing.
 */

#include <Engine/LaunchEngineLoop.hpp>
#include <Engine/Modules/LaunchApplicationModule.hpp>
#include <Engine/Modules/LaunchWindowModule.hpp>
#include <Launch/LaunchModuleStack.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{
    [[nodiscard]] const Launch::FModuleDescriptor *FindDescriptor ( const FStringView InName ) noexcept
    {
        for ( const Launch::FModuleDescriptor *const Descriptor : Launch::CollectRegisteredModules() )
        {
            if ( Descriptor->Name.find( InName ) != FStringView::npos )
            {
                return Descriptor;
            }
        }
        return nullptr;
    }
} // namespace

LUMEN_TEST( FRuntimeModules_Headless, DisableApplicationAndWindow )
{
    const Launch::FLaunchEngineConfig Config{ .bHeadless = true };
    const Launch::FCommandLine CommandLine;
    const Launch::FModuleDescriptor *const Application = FindDescriptor( "FLaunchApplicationModule" );
    const Launch::FModuleDescriptor *const Window      = FindDescriptor( "FLaunchWindowModule" );
    LUMEN_CHECK_TRUE( Application != nullptr );
    LUMEN_CHECK_TRUE( Window != nullptr );
    LUMEN_CHECK_FALSE( Application->IsEnabled( Config, CommandLine ) );
    LUMEN_CHECK_FALSE( Window->IsEnabled( Config, CommandLine ) );
    LUMEN_CHECK_EQ( Window->Requires.size(), 1ULL );
    LUMEN_CHECK_EQ( Window->Requires[0].Id, Application->Id );
}

LUMEN_TEST( FRuntimeModules_Headless, KeepWorldAndIdleRenderer )
{
    const Launch::FLaunchEngineConfig Config{ .bHeadless = true };
    Launch::FLaunchModuleStack Stack;
    LUMEN_CHECK_HAS_VALUE( Stack.StartAll( Config ) );
    LUMEN_CHECK_EQ( Stack.Num(), 2ULL );
    LUMEN_CHECK_TRUE( Stack.FindService<Launch::FLaunchApplicationModule>() == nullptr );
}

LUMEN_TEST( FLaunchMessageHandler, RequestsExitOnEvents )
{
    Launch::FLaunchEngineLoop::ResetExitRequest();
    Launch::FLaunchMessageHandler Handler;
    Handler.OnRequestExit();
    LUMEN_CHECK_TRUE( Launch::FLaunchEngineLoop::IsExitRequested() );

    Launch::FLaunchEngineLoop::ResetExitRequest();
    Handler.OnQuit();
    LUMEN_CHECK_TRUE( Launch::FLaunchEngineLoop::IsExitRequested() );

    Launch::FLaunchEngineLoop::ResetExitRequest();
    Handler.OnKeyDown( EKeys::R, false );
    LUMEN_CHECK_FALSE( Launch::FLaunchEngineLoop::IsExitRequested() );
    Handler.OnKeyDown( EKeys::Escape, false );
    LUMEN_CHECK_TRUE( Launch::FLaunchEngineLoop::IsExitRequested() );
    Launch::FLaunchEngineLoop::ResetExitRequest();
}

} // namespace Lumen
