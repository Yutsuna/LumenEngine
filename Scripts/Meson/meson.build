#{
# Scripts/Meson/meson.build
# Shared game declaration defaults, loaded before any game module.
#}

GamePlugins = ['UI']
if get_option('enable_console')
    GamePlugins += ['DevConsole']
endif
if get_option('enable_script_bridge')
    GamePlugins += ['Scripting']
endif

LumenGameDefinition = {
    'Type' : 'Game',
    'Private' : 'Private',
    'Public' : 'Public',
    'Depends' : ['Core', 'Scene', 'Renderer', 'Runtime', 'Launch', 'Shaders', 'Content'],
    'Plugins' : GamePlugins,
}
