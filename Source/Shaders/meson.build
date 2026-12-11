#{
# Source/Shaders/meson.build
# Source/Shaders meson entry-point
#}

ModuleDefinition = {
    'Name' : 'Shaders',
    'Type' : 'StaticLibrary',
    'SourceDir' : meson.current_source_dir(),
    'Private' : 'Private',
    'Public' : 'Public',
    'Tests' : 'Tests',
    'Benchmarks' : 'Benchmarks',
    'Depends' : ['Core'],
    'ResourceFiles' : files('Public/Lumen/Forward.glsl'),
    # The one header every client ShaderFiles program is cooked/validated against
    # (ShadersTests --forward). Declared here, by the owning module, so the Meson
    # machinery never hardcodes a path into this tree to find it.
    'ForwardShaderHeader' : files('Public/Lumen/Forward.glsl')[0],
}
