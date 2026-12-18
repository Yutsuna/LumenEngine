#{
# Source/Scripting/meson.build
# Language-agnostic scripting plugin: the script API built from the bus, permissions and the language registry.
# A language backend is a plugin of its own that depends on this one.
#}

ScriptingDepends = ['Core', 'Runtime']
if get_option('enable_console')
    # The console commands of this plugin register at its start: the console provider must be running by then.
    ScriptingDepends += ['DevConsole']
endif

ModuleDefinition = {
    'Name' : 'Scripting',
    'Type' : 'Plugin',
    'SourceDir' : meson.current_source_dir(),
    'Private' : 'Private',
    'Public' : 'Public',
    'Tests' : 'Tests',
    'Depends' : ScriptingDepends,
}
