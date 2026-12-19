#{
# Source/DevConsole/meson.build
# Developer console, provider and view: a plugin a game opts into through its Meson 'Plugins' list.
#}

ModuleDefinition = {
    'Name' : 'DevConsole',
    'Type' : 'Plugin',
    'SourceDir' : meson.current_source_dir(),
    'Private' : 'Private',
    'Tests' : 'Tests',
    'Depends' : ['Core', 'Runtime', 'UI', 'Scripting'],
    'ExtraTestIncludeDirectories' : [include_directories('../Scripting/Private')],
}
