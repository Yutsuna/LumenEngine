#{
# Source/Launch/meson.build
# Source/Launch meson entry-point
#}

if OSName == 'windows'
    LaunchTestPluginFile = 'libTestPlugin.dll'
elif OSName == 'darwin'
    LaunchTestPluginFile = 'libTestPlugin.dylib'
else
    LaunchTestPluginFile = 'libTestPlugin.so'
endif

ModuleDefinition = {
    'Name' : 'Launch',
    'Type' : 'SharedLibrary',
    'SourceDir' : meson.current_source_dir(),
    'Private' : 'Private',
    'Public' : 'Public',
    'Tests' : 'Tests',
    'Depends' : ['Core', 'Maths'],
    'TestsExcludeFiles' : ['Main.cpp'],
    'TestEnvironment' : ['LUMEN_TEST_PLUGIN_PATH=' + meson.project_build_root() / 'Source' / 'Meson' / 'Private' / LaunchTestPluginFile],
    'TestBuildDepends' : ['TestPlugin'],
}
