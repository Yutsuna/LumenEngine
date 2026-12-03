#{
# Source/meson.build
# Automatically lists and builds all modules.
#}

subdir('Meson/')

# subdir('Examples') in the root leaves its ModuleDefinition in this scope.
# Capture it before the loop below reuses the same variable name.
ExternalModuleDefinition = ModuleDefinition

ModuleNames = [
    'Core',
    'Maths',
    'RHI',
    # Backends are built before Renderer: Renderer links them as private dependencies
    # and selects one at startup. No backend is propagated to Renderer's consumers.
    'RHIOpenGL',
]

ModuleNames += [
    'Scene',
    'Renderer',
    'ShaderCompiler',
    'AppCore',
    'Launch',
    'Runtime',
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

# External modules are declared exactly like Source modules: one
# ModuleDefinition dict. Derive their path the same way, from SourceDir.
ModuleDefinitions += [ExternalModuleDefinition + {
    'SourceDirRel' : FileSystem.relative_to(ExternalModuleDefinition.get('SourceDir'), SourceRoot)
}]

subdir('Meson/Public')
subdir('Meson/Private')
subdir('Meson/Tests')
subdir('Meson/Benchmarks')
