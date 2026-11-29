/**
 * @file PluginHostTests.cpp
 * @brief Dynamic plugin lifecycle without statically linking the fixture.
 */

#include <HAL/PlatformDynamicLibrary.hpp>
#include <Plugins/PluginHost.hpp>
#include <Tests/UnitTest.hpp>

#include <cstdlib>

namespace Lumen
{

namespace
{
    constexpr Launch::FModuleId TestModuleId = 0x4c756d656e546573ULL;

    [[nodiscard]] FStringView PluginPath () noexcept
    {
        const AnsiChar *const Path = std::getenv( "LUMEN_TEST_PLUGIN_PATH" );
        return Path != nullptr ? FStringView( Path ) : FStringView{};
    }

    using FSetAbiVersion    = void ( * )( UInt32 ) noexcept;
    using FGetLiveInstances = UInt32 ( * )() noexcept;
} // namespace

LUMEN_INTEGRATION_TEST( FPluginHost_Load, CreateUnloadAndReload )
{
    const FStringView Path = PluginPath();
    LUMEN_CHECK_FALSE( Path.empty() );
    Launch::FModuleManager Manager;
    LUMEN_CHECK_HAS_VALUE( Manager.StartRooted( {}, {}, Launch::FLaunchEngineConfig{} ) );
    Launch::FPluginHost Host( Manager );

    auto CounterLibrary = HAL::FPlatformDynamicLibrary::Load( Path );
    LUMEN_CHECK_MSG( CounterLibrary.HasValue(),
                     CounterLibrary.HasValue() ? "Plugin loaded" : CounterLibrary.Error().Message.c_str() );
    auto CounterSymbol = CounterLibrary->GetSymbol( "LumenTestGetLiveInstances" );
    LUMEN_CHECK_HAS_VALUE( CounterSymbol );
    const auto GetLiveInstances = reinterpret_cast<FGetLiveInstances>( *CounterSymbol );

    LUMEN_CHECK_HAS_VALUE( Host.Load( Path ) );
    LUMEN_CHECK_EQ( GetLiveInstances(), 1U );
    LUMEN_CHECK_EQ( Manager.GetStatus( TestModuleId )->State, Launch::EModuleState::Live );

    const auto Refused = Host.Unload( "TestPlugin" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Host.IsLoaded( "TestPlugin" ) );
    LUMEN_CHECK_EQ( GetLiveInstances(), 1U );

    Manager.RequestUnload( TestModuleId );
    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );
    LUMEN_CHECK_EQ( GetLiveInstances(), 0U );
    LUMEN_CHECK_HAS_VALUE( Host.Unload( "TestPlugin" ) );
    LUMEN_CHECK_FALSE( Manager.GetStatus( TestModuleId ).HasValue() );
    CounterLibrary->Unload();

    LUMEN_CHECK_HAS_VALUE( Host.Load( Path ) );
    LUMEN_CHECK_EQ( Manager.GetStatus( TestModuleId )->State, Launch::EModuleState::Live );
    Host.Shutdown();
    LUMEN_CHECK_EQ( Host.Num(), 0ULL );
    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );
}

LUMEN_INTEGRATION_TEST( FPluginHost_Load, RejectsIncompatibleAbi )
{
    const FStringView Path = PluginPath();
    LUMEN_CHECK_FALSE( Path.empty() );
    auto Native = HAL::FPlatformDynamicLibrary::Load( Path );
    LUMEN_CHECK_HAS_VALUE( Native );
    auto Symbol = Native->GetSymbol( "LumenTestSetAbiVersion" );
    LUMEN_CHECK_HAS_VALUE( Symbol );
    const auto SetAbiVersion = reinterpret_cast<FSetAbiVersion>( *Symbol );

    Launch::FModuleManager Manager;
    LUMEN_CHECK_HAS_VALUE( Manager.StartRooted( {}, {}, Launch::FLaunchEngineConfig{} ) );
    Launch::FPluginHost Host( Manager );
    SetAbiVersion( Launch::PluginAbiVersion + 1U );
    const auto Result = Host.Load( Path );
    SetAbiVersion( Launch::PluginAbiVersion );

    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_EQ( Result.Error().Code, Launch::ELaunchErrorCode::InvalidConfiguration );
    LUMEN_CHECK_FALSE( Host.IsLoaded( "TestPlugin" ) );
    LUMEN_CHECK_EQ( Manager.Num(), 0ULL );
}

LUMEN_INTEGRATION_TEST( FPluginHost_Load, RollsBackInitializationFailure )
{
    const FStringView Path = PluginPath();
    LUMEN_CHECK_FALSE( Path.empty() );
    const AnsiChar *const Arguments[] = { "PluginHostTests", "-testpluginfail" };
    const Launch::FCommandLine CommandLine( 2, Arguments );
    Launch::FModuleManager Manager;
    LUMEN_CHECK_HAS_VALUE( Manager.StartRooted( {}, {}, Launch::FLaunchEngineConfig{}, CommandLine ) );
    Launch::FPluginHost Host( Manager );

    const auto Result = Host.Load( Path );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_EQ( Result.Error().Code, Launch::ELaunchErrorCode::ModuleCreationFailed );
    LUMEN_CHECK_FALSE( Host.IsLoaded( "TestPlugin" ) );
    LUMEN_CHECK_FALSE( Manager.GetStatus( TestModuleId ).HasValue() );
    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );
}

} // namespace Lumen
