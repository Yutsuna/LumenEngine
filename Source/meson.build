#{
# Source/meson.build
# Automatically lists and builds all modules.
#}

subdir('Meson/')

ExternalModuleDefinitions = ModuleDefinition

ModuleNames = [
    'Core',
    'RHI',
    'RHIOpenGL',
]

ModuleNames += [
    'Scene',
    'Renderer',
    'ShaderCompiler',
    'ShadersTests',
    'Shaders',
    'Content',
    'AppCore',
    'Runtime',
    'Launch',
    #'RHIVulkan',
    'UI',
]

if get_option('enable_console') and not get_option('enable_script_bridge')
    error('enable_console requires enable_script_bridge: the console evaluates Lua through Scripting.')
endif

if get_option('enable_script_bridge')
    ModuleNames += [
        'Scripting',
    ]
endif

if get_option('enable_console')
    ModuleNames += [
        'DevConsole',
    ]
endif

ModuleDefinitions = []

foreach ModuleName : ModuleNames
    if FileSystem.is_file(ModuleName / 'meson.build')
        subdir(ModuleName)
        ModuleDefinitions += [ModuleDefinition + {
            'SourceDirRel' : FileSystem.relative_to(ModuleDefinition.get('SourceDir'), SourceRoot)
        }]
    endif
endforeach

foreach Definition : ExternalModuleDefinitions
    ModuleDefinitions += [Definition + {
        'SourceDirRel' : FileSystem.relative_to(Definition.get('SourceDir'), SourceRoot)
    }]
endforeach

foreach Definition : ModuleDefinitions
    foreach Key, Value : Definition
        if not KnownModuleKeys.contains(Key)
            error('Module @0@: unknown definition key @1@.'.format(Definition.get('Name', '<unnamed>'), Key))
        endif
    endforeach
endforeach

# Single list of the resource suffixes packaged by directory semantics (shaders, fonts, scripts, mod
# descriptors, licences): the mechanism, the collision checks and the copies are suffix-agnostic.
PackagedResourceExtensions = ','.join(['.glsl', '.vert', '.frag', '.comp', '.ttf', '.otf', '.lua', '.toml', '.txt'])

# Packaged resources by directory semantics - automatic discovery, nothing to declare per file:
#   Public/**/<PackagedResourceExtensions> = exported: packaged structured (path relative to Public/ preserved)
#                       beside every target and test binary, so a loader search root holding
#                       that tree resolves <Lumen/...> includes by filesystem.
#   Private/**/<PackagedResourceExtensions> = self: packaged structured (path relative to Private/ preserved) beside
#                       the owning module's targets/tests only; those of a game go in its own `<Name>.resources`
#                       directory, so that no other game of the build tree finds them.
# No module declares shader files and no consumer assumes a flat basename: the stages consume
# the two global dicts below (relative path -> file); collisions are configure errors.
ExportedPackagedShaders = {}
PrivatePackagedShaders = {}
foreach Definition : ModuleDefinitions
    ModuleDir = Definition.get('SourceDir')

    PublicDirName = Definition.get('Public', 'Public')
    PublicPath = ModuleDir / PublicDirName
    if FileSystem.is_dir(PublicPath)
        ScanResult = run_command(PythonInterpreter, SourceGlobber, PublicPath, PublicPath, PackagedResourceExtensions, check : false)
        if ScanResult.returncode() != 0
            error('Could not list public shaders for module @0@: @1@'.format(Definition.get('Name'), ScanResult.stderr().strip()))
        endif
        foreach RelPath : ScanResult.stdout().strip().split('\n')
            RelPath = RelPath.strip()
            if RelPath != ''
                if ExportedPackagedShaders.has_key(RelPath)
                    error('Conflicting exported packaged shaders for @0@: @1@ and @2@.'.format(RelPath, ExportedPackagedShaders.get(RelPath).full_path(), ModuleDir / PublicDirName / RelPath))
                endif
                ExportedPackagedShaders += { RelPath : files(FileSystem.relative_to(ModuleDir / PublicDirName / RelPath, meson.current_source_dir()))[0] }
            endif
        endforeach
    endif

    PrivateDirName = Definition.get('Private', 'Private')
    PrivatePath = ModuleDir / PrivateDirName
    PrivatePackageDir = Definition.get('Type', '') == 'Game' ? Definition.get('Name') + ModuleResourceDirSuffix : ''
    if FileSystem.is_dir(PrivatePath)
        ScanResult = run_command(PythonInterpreter, SourceGlobber, PrivatePath, PrivatePath, PackagedResourceExtensions, check : false)
        if ScanResult.returncode() != 0
            error('Could not list private shaders for module @0@: @1@'.format(Definition.get('Name'), ScanResult.stderr().strip()))
        endif
        foreach RelPath : ScanResult.stdout().strip().split('\n')
            RelPath = RelPath.strip()
            if RelPath != ''
                PackagedPath = PrivatePackageDir / RelPath
                if PrivatePackagedShaders.has_key(PackagedPath)
                    error('Conflicting private packaged shaders for @0@: @1@ and @2@.'.format(PackagedPath, PrivatePackagedShaders.get(PackagedPath).full_path(), ModuleDir / PrivateDirName / RelPath))
                endif
                PrivatePackagedShaders += { PackagedPath : files(FileSystem.relative_to(ModuleDir / PrivateDirName / RelPath, meson.current_source_dir()))[0] }
            endif
        endforeach
    endif
endforeach

subdir('Meson/Public')
subdir('Meson/Private')
subdir('Meson/Tests')
subdir('Meson/Benchmarks')
