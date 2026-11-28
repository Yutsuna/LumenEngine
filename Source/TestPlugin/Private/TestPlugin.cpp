/**
 * @file TestPlugin.cpp
 * @brief Same-ABI dynamically loaded module fixture.
 */

#include <Engine/LaunchEngineModule.hpp>
#include <Plugins/PluginManifest.hpp>
#include <TestPluginExport.hpp>

/**
 * Private
 */

namespace
{

/**
 * @class FTestPluginModule
 * @brief Test plugin module implementation.
 */
class FTestPluginModule final : public Lumen::Launch::TModule<FTestPluginModule>
{
public:

    FTestPluginModule () noexcept
    {
        ++LiveInstances;
    }
    ~FTestPluginModule () noexcept override
    {
        --LiveInstances;
    }

    static inline Lumen::UInt32 LiveInstances = 0U;
};

Lumen::Launch::FModuleResult CreatePluginModule ( const Lumen::Launch::FModuleContext &InContext ) noexcept
{
    if ( InContext.GetCommandLine().HasSwitch( "testpluginfail" ) )
    {
        return Lumen::Launch::LaunchFailure( Lumen::Launch::ELaunchStage::Init,
                                             Lumen::Launch::ELaunchErrorCode::ModuleCreationFailed,
                                             "Intentional plugin initialization failure" );
    }
    return Lumen::TUniquePtr<Lumen::Launch::IEngineModule>( Lumen::MakeUnique<FTestPluginModule>() );
}

void DestroyPluginModule ( Lumen::Launch::IEngineModule *const InInstance ) noexcept
{
    const Lumen::TUniquePtr<Lumen::Launch::IEngineModule> Owned( InInstance );
}

constexpr Lumen::Launch::FModuleId TestPluginModuleId = 0x4c756d656e546573ULL;

Lumen::Launch::FModuleDescriptor Storage;
Lumen::Launch::FPluginManifest Manifest;
Lumen::UInt32 AbiVersion = Lumen::Launch::PluginAbiVersion;

} // namespace

/**
 * Public
 */

extern "C" TESTPLUGIN_EXPORT const Lumen::Launch::FPluginManifest *LumenGetPluginManifest () noexcept
{
    static const Lumen::Launch::FPluginDescriptor Entries[] = {
        { .StructSize = sizeof( Lumen::Launch::FPluginDescriptor ), .ModuleDescriptor = &Storage },
    };
    Storage.Id               = TestPluginModuleId;
    Storage.Name             = "TestPluginModule";
    Storage.QualifiedName    = "TestPluginModule";
    Storage.Provides         = {};
    Storage.Requires         = {};
    Storage.OptionalRequires = {};
    Storage.MultipleRequires = {};
    Storage.Before           = {};
    Storage.CliOptions       = {};
    Storage.Create           = &CreatePluginModule;
    Storage.Destroy          = &DestroyPluginModule;

    Manifest.StructSize      = sizeof( Lumen::Launch::FPluginManifest );
    Manifest.AbiVersion      = AbiVersion;
    Manifest.Name            = "TestPlugin";
    Manifest.DescriptorCount = 1U;
    Manifest.Descriptors     = Entries;
    return &Manifest;
}

extern "C" TESTPLUGIN_EXPORT void LumenTestSetAbiVersion ( const Lumen::UInt32 InVersion ) noexcept
{
    AbiVersion = InVersion;
}

extern "C" TESTPLUGIN_EXPORT Lumen::UInt32 LumenTestGetLiveInstances () noexcept
{
    return FTestPluginModule::LiveInstances;
}
