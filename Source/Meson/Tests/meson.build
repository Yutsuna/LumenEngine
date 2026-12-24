#{
# Source/Meson/Tests/meson.build
# Discovers and registers each module's test suite.
#
# Reads  : ModuleDefinitions, GlobalTestModules, GlobalModuleTargets, GlobalTestResourceTargets,
#          GlobalTestResourceInputs, PublicIncludes, ALL_WARNINGS,
#          PythonInterpreter, SourceGlobber, ShaderFileCopier, ModuleDefinition.get('TestBuildDepends'),
#          ModuleDefinition.get('ResourceFiles'), ModuleDefinition.get('TestResourceFiles'),
#          ModuleDefinition.get('ShaderFiles'), ModuleDefinition.get('ExtraCppArgs'), ModuleDefinition.get('TestWorkdir'),
#          ExportedPackagedShaders/PrivatePackagedShaders (global discovered dicts from Source/meson.build)
# Writes : GlobalTestResourceTargets, GlobalTestResourceInputs, test() targets
#}

if not get_option('enable_testing')
    subdir_done()
endif

# Structured packaged shaders beside every test binary (all test exes share this build
# directory), destinations preserving the packaged relative paths.
PackagedShaderTargets = []
if ExportedPackagedShaders.keys().length() > 0
    PackagedCopyCommand = [ PythonInterpreter, ShaderFileCopier, '@OUTPUT@' ]
    PackagedCopyInputs = []
    foreach RelPath, PackagedFile : ExportedPackagedShaders
        PackagedCopyInputs += PackagedFile
        PackagedCopyCommand += [ PackagedFile, meson.current_build_dir() / RelPath ]
    endforeach
    PackagedShaderTargets += custom_target(
        'TestPackagedShaders',
        input : PackagedCopyInputs + [ ShaderFileCopier ],
        output : 'TestPackagedShaders.stamp',
        command : PackagedCopyCommand,
    )
endif

# Pre-create per-module private packaged shader targets before the test loop so any module's
# TestBuildDepends can pull a later module's private shaders (e.g. RendererTests depending on Shaders).
GlobalTestPrivateShaderTargets = {}
foreach ModuleDefinition : ModuleDefinitions
    OwnerModuleName = ModuleDefinition.get('Name')
    OwnerModulePath = SourceRoot / ModuleDefinition.get('SourceDirRel')
    OwnerPrivatePath = OwnerModulePath / ModuleDefinition.get('Private', 'Private')

    PrivateCopyCommand = [ PythonInterpreter, ShaderFileCopier, '@OUTPUT@' ]
    PrivateCopyInputs = []
    foreach RelPath, PackagedFile : PrivatePackagedShaders
        if FileSystem.relative_to(PackagedFile.full_path(), OwnerPrivatePath).split('/')[0] != '..'
            PrivateCopyInputs += PackagedFile
            PrivateCopyCommand += [ PackagedFile, meson.current_build_dir() / RelPath ]
        endif
    endforeach
    if PrivateCopyInputs.length() > 0
        GlobalTestPrivateShaderTargets += {
            OwnerModuleName : custom_target(
                OwnerModuleName + 'TestPrivateShaders',
                input : PrivateCopyInputs + [ ShaderFileCopier ],
                output : OwnerModuleName + 'TestPrivateShaders.stamp',
                command : PrivateCopyCommand,
            )
        }
    endif
endforeach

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
            TestSources += files(meson.current_source_dir() / '..' / '..' / '..' / 'Scripts' / 'Meson' / 'TestRunner.cpp')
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
        # Extra module dependencies linked into this module's test executable only (resolved
        # after every module exists; e.g. Renderer tests consuming ShaderCompiler's loader).
        foreach DependencyName : ModuleDefinition.get('ExtraTestDepends', [])
            if not GlobalModules.has_key(DependencyName)
                error(
                    'Module @0@ tests depend on module @1@ which is not built yet or not found.'
                    .format(ModuleName, DependencyName)
                )
            endif
            TestDependencies += GlobalModules.get(DependencyName)
        endforeach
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
            if GlobalTestPrivateShaderTargets.has_key(DependencyName)
                TestBuildDepends += GlobalTestPrivateShaderTargets.get(DependencyName)
            endif
        endforeach

        ResourceTargets = []
        foreach ResourceFile : ModuleDefinition.get('ResourceFiles', []) + ModuleDefinition.get('TestResourceFiles', [])
            ResourceFileName = FileSystem.name(ResourceFile.full_path())
            if GlobalTestResourceTargets.has_key(ResourceFileName)
                if GlobalTestResourceInputs.get(ResourceFileName) != ResourceFile.full_path()
                    error('Conflicting test resources named @0@: @1@ and @2@.'.format(
                        ResourceFileName, GlobalTestResourceInputs.get(ResourceFileName), ResourceFile.full_path()))
                endif
            else
                GlobalTestResourceTargets += {
                    ResourceFileName : FileSystem.copyfile(ResourceFile, ResourceFileName),
                }
                GlobalTestResourceInputs += { ResourceFileName : ResourceFile.full_path() }
            endif
            ResourceTargets += GlobalTestResourceTargets.get(ResourceFileName)
        endforeach
        TestBuildDepends += ResourceTargets
        TestBuildDepends += PackagedShaderTargets

        if GlobalTestPrivateShaderTargets.has_key(ModuleName)
            TestBuildDepends += GlobalTestPrivateShaderTargets.get(ModuleName)
        endif

        # Tests resolve resources beside their own executable, not in the game's output directory.
        ShaderFiles = ModuleDefinition.get('ShaderFiles', [])
        if ShaderFiles.length() > 0
            TestShaderCopyCommand = [ PythonInterpreter, ShaderFileCopier, '@OUTPUT@' ]
            foreach ShaderFile : ShaderFiles
                TestShaderCopyCommand += [
                    ShaderFile,
                    meson.current_build_dir() / (ModuleName + ModuleResourceDirSuffix) / FileSystem.name(ShaderFile.full_path()),
                ]
            endforeach
            TestBuildDepends += custom_target(
                ModuleName + 'TestShaderCopies',
                input : ShaderFiles + [ ShaderFileCopier ],
                output : ModuleName + 'TestShaderCopies.stamp',
                command : TestShaderCopyCommand,
            )
        endif

        if ModuleDefinition.get('Type') == 'Game'
            TestBuildDepends += GlobalModuleTargets.get(ModuleName)
        endif

        TestWorkdir = ModuleDefinition.get('TestWorkdir', meson.project_source_root())

        TestCompileArguments = ModuleDefinition.get('ExtraCppArgs', [])
        if ModuleDefinition.get('Type') == 'Game' or ModuleDefinition.get('Type') == 'Plugin'
            TestCompileArguments += '-DLUMEN_MODULE_NAME="@0@"'.format(ModuleName)
        endif
        CompileArguments = ALL_WARNINGS + TestCompileArguments

        TestTarget = executable(
            '@0@Tests'.format(ModuleName),
            TestSources + ResourceTargets,
            include_directories : TestIncludeDirectories,
            dependencies : TestDependencies,
            cpp_args : CompileArguments,
            c_args : CompileArguments,
            build_by_default : false,
        )

        # Slow software-OpenGL and sanitizer suites need more than Meson's 30s default.
        TestTimeout = ModuleDefinition.get('TestTimeout', 120)

        test(
            '@0@Tests'.format(ModuleName),
            TestTarget,
            workdir : TestWorkdir,
            suite : ModuleName,
            env : TestEnvironment,
            timeout : TestTimeout,
            depends : TestBuildDepends,
        )
    endif
endforeach
