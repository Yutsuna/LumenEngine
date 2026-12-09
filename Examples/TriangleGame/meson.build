#{
# Examples/TriangleGame/meson.build
# Lumen TriangleGame example
#}

ModuleDefinition = {
    'Name'     : 'TriangleGame',
    'Type'     : 'Executable',
    'SourceDir': meson.current_source_dir(),
    'Private'  : 'Private',
    'Public'   : 'Public',
    'Depends'  : [ 'Core', 'Scene', 'Renderer', 'ShaderCompiler', 'Runtime', 'Launch', 'Shaders' ],
    'ResourceFiles' : files('Shaders/Triangle.vert', 'Shaders/Triangle.frag'),
}
