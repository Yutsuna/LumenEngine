#{
# Source/Renderer/meson.build
# Source/Renderer meson entry-point
#}

ModuleDefinition = {
    'Name' : 'Renderer',
    'Type' : 'SharedLibrary',
    'SourceDir' : meson.current_source_dir(),
    'Private' : 'Private',
    'Public' : 'Public',
    'Tests' : 'Tests',
    'Benchmarks' : 'Benchmarks',
    'Depends' : ['Core', 'Scene'],
    'PrivateDepends' : ['RHI', 'RHIOpenGL'],
    'TestBuildDepends' : ['Shaders'],
    # PT shader set is compiled by ShaderCompiler's loader in OpenGL tests (module-level
    # dependency direction stays ShaderCompiler -> Renderer; only test/benchmark consumers link both).
    'ExtraTestDepends' : ['ShaderCompiler'],
    'ExtraTestSources' : RHINullTestSupportSources,
    'ExtraTestIncludeDirectories' : [ RHIConformanceIncludeDirectories, RHIPrivateIncludeDirectories ],
    'TestTimeout' : 600,

    'ExtraBenchmarkSources' : RHINullTestSupportSources,
    # The frame benchmarks draw through the scene session of the OpenGL frame tests.
    'ExtraBenchmarkIncludeDirectories' : [
        RHIConformanceIncludeDirectories, RHIPrivateIncludeDirectories, include_directories('Tests') ],
    'BenchmarkTestDependency' : true,
    'ExtraBenchmarkDepends' : ['ShaderCompiler'],
    'BenchmarkPackagedShaders' : ['Shaders'],
}
