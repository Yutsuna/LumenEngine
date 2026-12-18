#{
# Scripts/Meson/meson.build
# Shared game declaration defaults, loaded before any game module.
#}

LumenGameDefinition = {
    'Type' : 'Game',
    'Private' : 'Private',
    'Public' : 'Public',
    'Depends' : ['Core', 'Scene', 'Renderer', 'Runtime', 'Launch', 'Shaders', 'Content'],
    # Modules of Type 'Plugin' linked whole into the game executable and its tests.
    'Plugins' : get_option('enable_console') ? ['UI', 'DevConsole'] : ['UI'],
}
