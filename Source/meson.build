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

subdir('Meson/Public')
subdir('Meson/Private')
subdir('Meson/Tests')
subdir('Meson/Benchmarks')
