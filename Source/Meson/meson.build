#{
# Source/Meson/meson.build
# Common project meson definitions.
#}

ALL_WARNINGS = [
    '-Wall',
    '-Wextra',
    '-Wpedantic',
    '-Wshadow',
    '-Wnon-virtual-dtor',
    '-Wold-style-cast',
    '-Wcast-align',
    '-Wunused',
    '-Woverloaded-virtual',
    '-Wconversion',
    '-Wsign-conversion',
    '-Wnull-dereference',
    '-Wdouble-promotion',
    '-Wformat=2',
    '-Wimplicit-fallthrough',
    '-Wno-missing-braces',
    '-Werror',
    '-fvisibility=hidden',
    '-fvisibility-inlines-hidden',
    '-MMD',
    '-Wno-uninitialized',
    '-Wno-error=cpp',
]

add_project_arguments('-DLUMEN_WITH_SCRIPT_BRIDGE=' + get_option('enable_script_bridge').to_int().to_string(), language : 'cpp')

if get_option('buildtype') in ['debug', 'debugoptimized']
    add_project_arguments('-DLUMEN_BUILD_DEBUG', language: 'cpp')
endif

# glibc emits a noisy #warning when _FORTIFY_SOURCE is active without optimization.
# Use -Og in debug so __OPTIMIZE__ is defined while keeping debug-friendly codegen.
if get_option('optimization') == '0'
    ALL_WARNINGS += '-Og'
endif

FileSystem = import('fs')
OSName = host_machine.system()

PythonInterpreter = find_program('python3')
SourceGlobber = files(meson.current_source_dir() / '..' / '..' / 'Scripts' / 'Meson' / 'MesonRGlobSourceFiles.py')
ShaderManifestGenerator = files(meson.current_source_dir() / '..' / '..' / 'Scripts' / 'Meson' / 'GenerateShaderManifest.py')
ShaderFileCopier = files(meson.current_source_dir() / '..' / '..' / 'Scripts' / 'Meson' / 'CopyFile.py')
# `<Name>.resources`, beside the executables: what belongs to one module alone, since every game of a build tree shares
# their directory. The suffix keeps it from colliding with the `<Name>` executable of hosts that give it none.
ModuleResourceDirSuffix = '.resources'

GlobalModules = {}
GlobalTestModules = {}
# Built targets by module name; used for test-only build dependencies.
GlobalModuleTargets = {}
GlobalTestResourceTargets = {}
GlobalTestResourceInputs = {}
PublicIncludes = {}

# Modules of Type 'Plugin', by name: the whole-archive dependency (keeps the static registrar) and
# the other plugins each one requires, itself included in neither.
GlobalPluginDependencies = {}
GlobalPluginRequirements = {}

# Shared-library targets to stage next to Windows executables (no PATH needed).
RuntimeLibraries = []

SourceRoot = meson.project_source_root() / 'Source'

ModuleDefinitions = []
KnownModuleKeys = [
    'Name', 'Type', 'SourceDir', 'SourceDirRel', 'Private', 'Public', 'Tests', 'Benchmarks',
    'Depends', 'PrivateDepends', 'ExternalDeps', 'ExtraCppArgs', 'Plugins',
    'ResourceFiles', 'TestResourceFiles', 'ShaderFiles',
    'ExtraTestSources', 'ExtraTestIncludeDirectories', 'ExtraTestDependencies', 'TestBuildDepends',
    'ExtraTestDepends', 'TestEnvironment', 'TestWorkdir', 'TestTimeout', 'TestsExcludeFiles',
    'ExtraBenchmarkSources', 'ExtraBenchmarkIncludeDirectories', 'ExtraBenchmarkDependencies', 'BenchmarkTestDependency',
    'ExtraBenchmarkDepends', 'BenchmarkPackagedShaders',
]
