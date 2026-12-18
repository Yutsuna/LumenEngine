#{
# Source/UI/meson.build
# 2D overlay plugin: font atlas, overlay geometry builder, the post feature drawing it and the layer provider.
#}

ModuleDefinition = {
    'Name' : 'UI',
    'Type' : 'Plugin',
    'SourceDir' : meson.current_source_dir(),
    'Private' : 'Private',
    'Public' : 'Public',
    'Tests' : 'Tests',
    'Depends' : ['Core', 'Renderer', 'Runtime', 'ShaderCompiler', 'Shaders', 'Content'],
    'TestBuildDepends' : ['Shaders'],
    'ExternalDeps' : [dependency('freetype2', required : true)],
}
