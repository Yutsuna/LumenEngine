#{
# Source/Meson/Tests/meson.build
# Discovers and registers each module's test suite.
#
# Reads  : ModuleDefinitions, GlobalTestModules, GlobalModuleTargets, PublicIncludes, ALL_WARNINGS,
#          PythonInterpreter, SourceGlobber, ModuleDefinition.get('TestBuildDepends'),
#          ModuleDefinition.get('ResourceFiles'), ModuleDefinition.get('TestWorkdir')
# Writes : (nothing; only registers `test()` targets)
#}

if not get_option('enable_testing')
    subdir_done()
endif

foreach ModuleDefinition : ModuleDefinitions
    ModuleName = ModuleDefinition.get('Name')
    ModuleSourceDirRel = ModuleDefinition.get('SourceDirRel')

    ModulePath = SourceRoot / ModuleSourceDirRel
    PrivatePath = ModulePath / ModuleDefinition.get('Private', 'Private')
    TestsPath = ModulePath / ModuleDefinition.get('Tests', 'Tests')

    TestSources = []

    if FileSystem.is_dir(TestsPath)
        FindTestResult = run_command(PythonInterpreter, SourceGlobber, TestsPath, meson.current_source_dir(), check : false)
        if FindTestResult.returncode() != 0
            error(
                'Could not list tests for module @0@: @1@'
                .format(ModuleName, FindTestResult.stderr().strip())
            )
        endif
        foreach FilePath : FindTestResult.stdout().strip().split('\n')
            FilePath = FilePath.strip()
            if FilePath != ''
                TestSources += files(FilePath)
            endif
        endforeach
    endif

    TestSources += ModuleDefinition.get('ExtraTestSources', [])

    if TestSources.length() > 0
        HasCustomTestMain = FileSystem.is_file(TestsPath / 'Main.cpp')\
or FileSystem.is_file(TestsPath / 'TestMain.cpp')

        if not HasCustomTestMain
            TestSources += files(meson.project_source_root() / 'Scripts' / 'Meson' / 'TestRunner.cpp')
        endif

        PrivateDirectory = ModuleDefinition.get('Private', 'Private')
        TestsDirectory = ModuleDefinition.get('Tests', 'Tests')

        RelPrivatePath = FileSystem.relative_to(PrivatePath, meson.current_source_dir())
        RelTestsPath = FileSystem.relative_to(TestsPath, meson.current_source_dir())

        TestIncludeDirectories = PublicIncludes.get(ModuleName, [])
        TestIncludeDirectories += include_directories(RelTestsPath)

        if FileSystem.is_dir(RelPrivatePath)
            TestIncludeDirectories += include_directories(RelPrivatePath)
        endif
        TestIncludeDirectories += ModuleDefinition.get('ExtraTestIncludeDirectories', [])

        TestDependencies = [GlobalTestModules.get(ModuleName)]
        TestDependencies += ModuleDefinition.get('ExtraTestDependencies', [])
        TestEnvironment = ModuleDefinition.get('TestEnvironment', [])

        # Build-only targets: available at test runtime but never linked into the binary.
        TestBuildDepends = []
        foreach DependencyName : ModuleDefinition.get('TestBuildDepends', [])
            if not GlobalModuleTargets.has_key(DependencyName)
                error(
                    'Module @0@ tests build-depend on @1@ which is not built yet or not found.'
                    .format(ModuleName, DependencyName)
                )
            endif
            TestBuildDepends += GlobalModuleTargets.get(DependencyName)
        endforeach

        ResourceTargets = []
        foreach ResourceFile : ModuleDefinition.get('ResourceFiles', [])
            ResourceTargets += FileSystem.copyfile(ResourceFile, FileSystem.name(ResourceFile.full_path()))
        endforeach
        TestBuildDepends += ResourceTargets

        TestWorkdir = ModuleDefinition.get('TestWorkdir', meson.project_source_root())

        CompileArguments = ALL_WARNINGS

        TestTarget = executable(
            '@0@Tests'.format(ModuleName),
            TestSources + ResourceTargets,
            include_directories : TestIncludeDirectories,
            dependencies : TestDependencies,
            cpp_args : CompileArguments,
            c_args : CompileArguments,
            build_by_default : false,
        )

        test(
            '@0@Tests'.format(ModuleName),
            TestTarget,
            workdir : TestWorkdir,
            suite : ModuleName,
            env : TestEnvironment,
            depends : TestBuildDepends,
        )
    endif
endforeach
