#{
# Source/Scripting/meson.build
# Scripting plugin: the script API built from the bus, permissions, the language registry, the mod system and the
# Lua language (Private/Lua), the one script language of the engine.
# MSYS2 ships Lua 5.5 only and the code builds against 5.4 as well: take whichever pkg-config finds.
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
    'ExternalDeps' : [dependency(['lua5.5', 'lua5.4', 'lua'], version : '>=5.4', required : true)],
}
