#{
# Source/Meson/Benchmarks/meson.build
# Discovers and registers each module's benchmark suite.
# Reads  : ModuleDefinitions, GlobalModules, PublicIncludes, ALL_WARNINGS,
#          PythonInterpreter, SourceGlobber,
#          ModuleDefinition.get('Depends'), ModuleDefinition.get('PrivateDepends')
# Writes : (nothing; only registers `benchmark()` targets)
#}

if not get_option('enable_benchmarking')
    subdir_done()
endif

foreach ModuleDefinition : ModuleDefinitions
    ModuleName = ModuleDefinition.get('Name')
    ModuleSourceDirRel = ModuleDefinition.get('SourceDirRel')
    ModuleDependencies = ModuleDefinition.get('Depends', []) + ModuleDefinition.get('PrivateDepends', [])

    ModulePath = SourceRoot / ModuleSourceDirRel
    PrivatePath = ModulePath / ModuleDefinition.get('Private', 'Private')
    BenchmarksPath = ModulePath / ModuleDefinition.get('Benchmarks', 'Benchmarks')

    BenchmarkSources = []

    if FileSystem.is_dir(BenchmarksPath)
        FindBenchmarkResult = run_command(PythonInterpreter, SourceGlobber, BenchmarksPath, meson.current_source_dir(), check : false)
        if FindBenchmarkResult.returncode() != 0
            error(
                'Could not list benchmarks for module @0@: @1@'
                .format(ModuleName, FindBenchmarkResult.stderr().strip())
            )
        endif
        foreach FilePath : FindBenchmarkResult.stdout().strip().split('\n')
            FilePath = FilePath.strip()
            if FilePath != ''
                BenchmarkSources += files(FilePath)
            endif
        endforeach
    endif

    BenchmarkSources += ModuleDefinition.get('ExtraBenchmarkSources', [])

    if BenchmarkSources.length() > 0
        HasCustomBenchmarkMain = FileSystem.is_file(BenchmarksPath / 'Main.cpp')\
or FileSystem.is_file(BenchmarksPath / 'BenchmarkMain.cpp')

        if not HasCustomBenchmarkMain
            BenchmarkSources += files(meson.current_source_dir() / '..' / '..' / '..' / 'Scripts' / 'Meson' / 'BenchRunner.cpp')
        endif

        PrivateDirectory = ModuleDefinition.get('Private', 'Private')
        BenchmarksDirectory = ModuleDefinition.get('Benchmarks', 'Benchmarks')

        RelPrivatePath = FileSystem.relative_to(PrivatePath, meson.current_source_dir())
        RelBenchmarksPath = FileSystem.relative_to(BenchmarksPath, meson.current_source_dir())

        BenchmarkIncludeDirectories = PublicIncludes.get(ModuleName, [])
        BenchmarkIncludeDirectories += include_directories(RelBenchmarksPath)

        if FileSystem.is_dir(RelPrivatePath)
            BenchmarkIncludeDirectories += include_directories(RelPrivatePath)
        endif
        BenchmarkIncludeDirectories += ModuleDefinition.get('ExtraBenchmarkIncludeDirectories', [])

        if ModuleDefinition.get('BenchmarkTestDependency', false)
            BenchmarkDependencies = [GlobalTestModules.get(ModuleName)]
        else
            BenchmarkDependencies = [GlobalModules.get(ModuleName)]
        endif
        BenchmarkDependencies += ModuleDefinition.get('ExtraBenchmarkDependencies', [])
        # Extra module dependencies linked into this module's benchmark executable only
        # (resolved after every module exists; e.g. Renderer benchmarks consuming ShaderCompiler).
        foreach DependencyName : ModuleDefinition.get('ExtraBenchmarkDepends', [])
            if not GlobalModules.has_key(DependencyName)
                error(
                    'Module @0@ benchmarks depend on module @1@ which is not built yet or not found.'
                    .format(ModuleName, DependencyName)
                )
            endif
            BenchmarkDependencies += GlobalModules.get(DependencyName)
        endforeach

        if ModuleName != 'Core' and GlobalModules.has_key('Core')\
and not ModuleDependencies.contains('Core')
            BenchmarkDependencies += GlobalModules.get('Core')
        endif

        # Packaged shader trees beside this benchmark executable (loader search roots at runtime):
        # the exported <Lumen/...> tree plus the private trees of the listed owner modules.
        BenchmarkShaderDepends = []
        BenchmarkShaderModules = ModuleDefinition.get('BenchmarkPackagedShaders', [])
        if BenchmarkShaderModules.length() > 0
            if ExportedPackagedShaders.keys().length() > 0
                BenchmarkPackagedCopyCommand = [ PythonInterpreter, ShaderFileCopier, '@OUTPUT@' ]
                BenchmarkPackagedCopyInputs = []
                foreach RelPath, PackagedFile : ExportedPackagedShaders
                    BenchmarkPackagedCopyInputs += PackagedFile
                    BenchmarkPackagedCopyCommand += [ PackagedFile, meson.current_build_dir() / RelPath ]
                endforeach
                BenchmarkShaderDepends += custom_target(
                    ModuleName + 'BenchmarkPackagedShaders',
                    input : BenchmarkPackagedCopyInputs + [ ShaderFileCopier ],
                    output : ModuleName + 'BenchmarkPackagedShaders.stamp',
                    command : BenchmarkPackagedCopyCommand,
                )
            endif
            foreach OwnerDefinition : ModuleDefinitions
                OwnerName = OwnerDefinition.get('Name')
                if BenchmarkShaderModules.contains(OwnerName)
                    OwnerPrivatePath = OwnerDefinition.get('SourceDir') / OwnerDefinition.get('Private', 'Private')
                    BenchmarkPrivateCopyCommand = [ PythonInterpreter, ShaderFileCopier, '@OUTPUT@' ]
                    BenchmarkPrivateCopyInputs = []
                    foreach RelPath, PackagedFile : PrivatePackagedShaders
                        if FileSystem.relative_to(PackagedFile.full_path(), OwnerPrivatePath).split('/')[0] != '..'
                            BenchmarkPrivateCopyInputs += PackagedFile
                            BenchmarkPrivateCopyCommand += [ PackagedFile, meson.current_build_dir() / RelPath ]
                        endif
                    endforeach
                    if BenchmarkPrivateCopyInputs.length() > 0
                        BenchmarkShaderDepends += custom_target(
                            ModuleName + 'Benchmark' + OwnerName + 'PrivateShaders',
                            input : BenchmarkPrivateCopyInputs + [ ShaderFileCopier ],
                            output : ModuleName + 'Benchmark' + OwnerName + 'PrivateShaders.stamp',
                            command : BenchmarkPrivateCopyCommand,
                        )
                    endif
                endif
            endforeach
        endif

        CompileArguments = ALL_WARNINGS

        BenchmarkTarget = executable(
            '@0@Benchmarks'.format(ModuleName),
            BenchmarkSources,
            include_directories : BenchmarkIncludeDirectories,
            dependencies : BenchmarkDependencies,
            cpp_args : CompileArguments,
            c_args : CompileArguments,
            build_by_default : false,
        )

        benchmark(
            '@0@Benchmarks'.format(ModuleName),
            BenchmarkTarget,
            workdir : meson.project_source_root(),
            suite : ModuleName,
            timeout : 0, #<< Benchmarks are long by nature; the 30s default kills whole suites.
            depends : BenchmarkShaderDepends,
        )
    endif
endforeach
