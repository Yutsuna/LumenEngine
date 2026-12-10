#{
# Source/meson.build
# Automatically lists and builds all modules.
#}

subdir('Meson/')

ExternalModuleDefinition = ModuleDefinition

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
    'AppCore',
    'Runtime',
    'Launch',
    'TestPlugin'
    #'RHIVulkan',
]

ModuleDefinitions = []

foreach ModuleName : ModuleNames
    if FileSystem.is_file(ModuleName / 'meson.build')
        subdir(ModuleName)
        ModuleDefinitions += [ModuleDefinition + {
            'SourceDirRel' : FileSystem.relative_to(ModuleDefinition.get('SourceDir'), SourceRoot)
        }]
    endif
endforeach

ModuleDefinitions += [ExternalModuleDefinition + {
    'SourceDirRel' : FileSystem.relative_to(ExternalModuleDefinition.get('SourceDir'), SourceRoot)
}]

foreach Definition : ModuleDefinitions
    foreach Key, Value : Definition
        if not KnownModuleKeys.contains(Key)
            error('Module @0@: unknown definition key @1@.'.format(Definition.get('Name', '<unnamed>'), Key))
        endif
    endforeach
endforeach

subdir('Meson/Public')
subdir('Meson/Private')
subdir('Meson/Tests')
subdir('Meson/Benchmarks')
