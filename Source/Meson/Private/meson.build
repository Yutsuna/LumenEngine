#{
# Source/Meson/Private/meson.build
# Builds each module's target from its Private/ sources.
#
# Reads  : ModuleDefinitions, PublicIncludes, GlobalModules, GlobalModuleTargets, ALL_WARNINGS, OSName,
#          PythonInterpreter, SourceGlobber, ShaderManifestGenerator, ShaderFileCopier,
#          ModuleDefinition.get('Depends'), ModuleDefinition.get('PrivateDepends'),
#          ModuleDefinition.get('TestsExcludeFiles'), ModuleDefinition.get('ResourceFiles'),
#          ModuleDefinition.get('ShaderFiles'), ModuleDefinition.get('ExtraCppArgs'),
#          ModuleDefinition.get('Plugins'), ExportedPackagedShaders/PrivatePackagedShaders (global discovered dicts from Source/meson.build)
# Writes : GlobalModules, GlobalTestModules, GlobalModuleTargets, GlobalPluginDependencies,
#          GlobalPluginRequirements, RuntimeLibraries
#}

# Structured packaged shaders: one copy target for the whole stage (every Private target shares
# this build directory, executables included), destinations preserve the packaged relative paths.
PackagedShaderTargets = []
if ExportedPackagedShaders.keys().length() > 0
    PackagedCopyCommand = [ PythonInterpreter, ShaderFileCopier, '@OUTPUT@' ]
    PackagedCopyInputs = []
    foreach RelPath, PackagedFile : ExportedPackagedShaders
        PackagedCopyInputs += PackagedFile
        PackagedCopyCommand += [ PackagedFile, meson.current_build_dir() / RelPath ]
    endforeach
    PackagedShaderTargets += custom_target(
        'PackagedShaders',
        input : PackagedCopyInputs + [ ShaderFileCopier ],
        output : 'PackagedShaders.stamp',
        command : PackagedCopyCommand,
        build_by_default : true,
    )
endif

PrivateShaderTargets = []

foreach ModuleDefinition : ModuleDefinitions
    ModuleName = ModuleDefinition.get('Name')
    ModuleType = ModuleDefinition.get('Type', 'StaticLibrary')
    ModuleSourceDirRel = ModuleDefinition.get('SourceDirRel')
    ModuleDependencies = ModuleDefinition.get('Depends', [])

    ModulePath = SourceRoot / ModuleSourceDirRel
    PrivatePath = ModulePath / ModuleDefinition.get('Private', 'Private')

    PublicIncludeDirectories = PublicIncludes.get(ModuleName, [])
    IncludeDirectories = PublicIncludeDirectories

    PrivateDirectory = ModuleDefinition.get('Private', 'Private')
    RelPrivatePath = FileSystem.relative_to(PrivatePath, meson.current_source_dir())

    if FileSystem.is_dir(RelPrivatePath)
        IncludeDirectories += include_directories(RelPrivatePath)
    endif

    PrivateSources = []

    if FileSystem.is_dir(PrivatePath)
        FindResult = run_command(PythonInterpreter, SourceGlobber, PrivatePath, meson.current_source_dir(), check : false)
        if FindResult.returncode() != 0
            error(
                'Could not list sources for module @0@: @1@'
                .format(ModuleName, FindResult.stderr().strip())
            )
        endif
        foreach FilePath : FindResult.stdout().strip().split('\n')
            FilePath = FilePath.strip()
            if FilePath != ''
                PrivateSources += files(FilePath)
            endif
        endforeach
    endif

    TestsExcludeFiles = ModuleDefinition.get('TestsExcludeFiles', [])
    HasTestExclusions = TestsExcludeFiles.length() > 0
    ExcludedPrivateFiles = []
    TestPrivateSources = PrivateSources

    if HasTestExclusions and ModuleType != 'SharedLibrary'
        error(
            'Module @0@: TestsExcludeFiles is only supported by SharedLibrary modules.'
            .format(ModuleName)
        )
    endif

    if HasTestExclusions
        foreach ExcludedFileName : TestsExcludeFiles
            ExcludedFilePath = RelPrivatePath / ExcludedFileName
            if not FileSystem.is_file(ExcludedFilePath)
                error(
                    'Module @0@ tests exclude @1@, which does not exist.'
                    .format(ModuleName, ExcludedFilePath)
                )
            endif
            ExcludedPrivateFiles += files(ExcludedFilePath)
        endforeach

        TestPrivateSources = []
        foreach SourcePath : PrivateSources
            if not ExcludedPrivateFiles.contains(SourcePath)
                TestPrivateSources += SourcePath
            endif
        endforeach

        if TestPrivateSources.length() == 0
            error(
                'Module @0@: TestsExcludeFiles removes every private source.'
                .format(ModuleName)
            )
        endif
    endif

    ResolvedDependencies = []
    ResolvedPrivateDependencies = []

    foreach DependencyName : ModuleDependencies
        if not GlobalModules.has_key(DependencyName)
            error(
                'Module @0@ depends on @1@ which is not built yet or not found.'
                .format(ModuleName, DependencyName)
            )
        endif
        ResolvedDependencies += GlobalModules.get(DependencyName)
    endforeach

    # Private dependencies are compiled and linked into this module's target but are
    # deliberately absent from the dependency exported to consumers.
    foreach DependencyName : ModuleDefinition.get('PrivateDepends', [])
        if not GlobalModules.has_key(DependencyName)
            error(
                'Module @0@ privately depends on @1@ which is not built yet or not found.'
                .format(ModuleName, DependencyName)
            )
        endif
        ResolvedPrivateDependencies += GlobalModules.get(DependencyName)
    endforeach

    TargetDependencies = ResolvedDependencies + ResolvedPrivateDependencies

    # A plugin only registers itself when linked whole, which a game asks for through 'Plugins'.
    RequiredPlugins = []
    foreach DependencyName : ModuleDependencies + ModuleDefinition.get('PrivateDepends', [])
        if GlobalPluginDependencies.has_key(DependencyName)
            if ModuleType != 'Plugin'
                error(
                    'Module @0@ depends on the plugin @1@: only a plugin may, a game lists it in Plugins.'
                    .format(ModuleName, DependencyName)
                )
            endif
            RequiredPlugins += DependencyName
        endif
    endforeach

    if ModuleDefinition.has_key('Plugins') and ModuleType != 'Game'
        error('Module @0@: Plugins is only supported by Game modules.'.format(ModuleName))
    endif

    LinkedPluginDependencies = []
    ListedPlugins = ModuleDefinition.get('Plugins', [])
    foreach PluginName : ListedPlugins
        if not GlobalPluginDependencies.has_key(PluginName)
            error('Module @0@: unknown plugin @1@.'.format(ModuleName, PluginName))
        endif
        foreach RequiredName : GlobalPluginRequirements.get(PluginName)
            if not ListedPlugins.contains(RequiredName)
                error(
                    'Module @0@: plugin @1@ requires plugin @2@, which is not listed in Plugins.'
                    .format(ModuleName, PluginName, RequiredName)
                )
            endif
        endforeach
        LinkedPluginDependencies += GlobalPluginDependencies.get(PluginName)
    endforeach

    ResolvedDependencies += ModuleDefinition.get('ExternalDeps', [])
    TargetDependencies += ModuleDefinition.get('ExternalDeps', [])

    ModuleCompileArguments = ModuleDefinition.get('ExtraCppArgs', [])
    if ModuleType == 'Game' or ModuleType == 'Plugin'
        ModuleCompileArguments += '-DLUMEN_MODULE_NAME="@0@"'.format(ModuleName)
    endif
    if ModuleType == 'Plugin'
        ModuleCompileArguments += '-DLUMEN_PLUGIN_DEPENDENCIES="@0@"'.format(','.join(RequiredPlugins))
    endif
    CompileArguments = ALL_WARNINGS + ModuleCompileArguments

    ResourceTargets = PackagedShaderTargets

    # Self-packaged shaders: this module's own Private/**/*.glsl beside its targets only.
    PrivateCopyCommand = [ PythonInterpreter, ShaderFileCopier, '@OUTPUT@' ]
    PrivateCopyInputs = []
    foreach RelPath, PackagedFile : PrivatePackagedShaders
        if FileSystem.relative_to(PackagedFile.full_path(), PrivatePath).split('/')[0] != '..'
            PrivateCopyInputs += PackagedFile
            PrivateCopyCommand += [ PackagedFile, meson.current_build_dir() / RelPath ]
        endif
    endforeach
    if PrivateCopyInputs.length() > 0
        PrivateShaderTarget = custom_target(
            ModuleName + 'PrivateShaders',
            input : PrivateCopyInputs + [ ShaderFileCopier ],
            output : ModuleName + 'PrivateShaders.stamp',
            command : PrivateCopyCommand,
            build_by_default : true,
        )
        ResourceTargets += PrivateShaderTarget
        PrivateShaderTargets += PrivateShaderTarget
    endif

    foreach ResourceFile : ModuleDefinition.get('ResourceFiles', [])
        ResourceTargets += FileSystem.copyfile(ResourceFile, FileSystem.name(ResourceFile.full_path()))
    endforeach

    # ShaderFiles: module-scoped program copies, build-time interface cooking and a generated
    # manifest unit. ResourceFiles above stays the flat loose-file contract for existing modules.
    ShaderTargets = []
    ShaderManifestTargets = []
    ShaderFiles = ModuleDefinition.get('ShaderFiles', [])

    if ShaderFiles.length() > 0
        if ModuleType == 'StaticLibrary'
            error('Module @0@: ShaderFiles is not supported for StaticLibrary modules (the generated manifest registrar would be dropped by the linker); use SharedLibrary or Executable.'.format(ModuleName))
        endif

        DeclaredResourcePaths = []
        foreach DeclaredResource : ModuleDefinition.get('ResourceFiles', [])
            DeclaredResourcePaths += DeclaredResource.full_path()
        endforeach

        ShaderPrograms = {}
        ShaderProgramKeys = []
        foreach ShaderFile : ShaderFiles
            if DeclaredResourcePaths.contains(ShaderFile.full_path())
                error('Module @0@: @1@ is listed in both ShaderFiles and ResourceFiles.'.format(ModuleName, FileSystem.name(ShaderFile.full_path())))
            endif

            ShaderFileName = FileSystem.name(ShaderFile.full_path())
            if ShaderFileName.endswith('.vert')
                ShaderStem = FileSystem.replace_suffix(ShaderFileName, '')
                ShaderKind = 'Vertex'
            elif ShaderFileName.endswith('.frag')
                ShaderStem = FileSystem.replace_suffix(ShaderFileName, '')
                ShaderKind = 'Pixel'
            else
                error('Module @0@: ShaderFiles entry @1@ is neither a .vert nor a .frag file.'.format(ModuleName, ShaderFileName))
            endif

            ShaderProgramKey = ShaderStem + ':' + ShaderKind
            if ShaderProgramKeys.contains(ShaderProgramKey)
                error('Module @0@: duplicate @1@ shader for program @2@.'.format(ModuleName, ShaderKind, ShaderStem))
            endif
            ShaderProgramKeys += ShaderProgramKey
            ShaderPrograms += { ShaderStem : ShaderPrograms.get(ShaderStem, {}) + { ShaderKind : ShaderFile } }
        endforeach

        ShaderPairParts = []
        ShaderCopyCommand = [ PythonInterpreter, ShaderFileCopier, '@OUTPUT@' ]
        foreach ShaderStem, ShaderProgram : ShaderPrograms
            if not ShaderProgramKeys.contains(ShaderStem + ':Vertex') or not ShaderProgramKeys.contains(ShaderStem + ':Pixel')
                error('Module @0@: shader program @1@ must declare both a .vert and a .frag file.'.format(ModuleName, ShaderStem))
            endif

            ShaderPairParts += '{"name":"@0@","vertex":"@1@/@2@","pixel":"@1@/@3@"}'.format(
                ShaderStem,
                ModuleName + ModuleResourceDirSuffix,
                FileSystem.name(ShaderProgram.get('Vertex').full_path()),
                FileSystem.name(ShaderProgram.get('Pixel').full_path()),
            )
            ShaderCopyCommand += [
                ShaderProgram.get('Vertex'),
                meson.current_build_dir() / (ModuleName + ModuleResourceDirSuffix) / FileSystem.name(ShaderProgram.get('Vertex').full_path()),
                ShaderProgram.get('Pixel'),
                meson.current_build_dir() / (ModuleName + ModuleResourceDirSuffix) / FileSystem.name(ShaderProgram.get('Pixel').full_path()),
            ]
        endforeach

        ShaderTargets += custom_target(
            ModuleName + 'ShaderCopies',
            input : ShaderFiles + [ ShaderFileCopier ],
            output : ModuleName + 'ShaderCopies.stamp',
            command : ShaderCopyCommand,
            build_by_default : true,
        )

        if not GlobalModuleTargets.has_key('ShadersTests')
            error('Module @0@: ShaderFiles requires the ShadersTests module to be built first.'.format(ModuleName))
        endif
        ShaderTestExe = GlobalModuleTargets.get('ShadersTests')
        # The forward header lives in the Shaders module's exported tree at the canonical
        # <Lumen/Forward.glsl> include path; derive it from that module's own declared
        # directories - no source-tree path, no per-file declaration.
        ForwardGlslPath = ''
        foreach Definition : ModuleDefinitions
            if Definition.get('Name') == 'Shaders'
                ForwardGlslPath = Definition.get('SourceDir') / Definition.get('Public', 'Public') / 'Lumen' / 'Forward.glsl'
            endif
        endforeach
        if ForwardGlslPath == '' or not FileSystem.is_file(ForwardGlslPath)
            error('Module @0@: ShaderFiles requires the Shaders module exported header at Lumen/Forward.glsl.'.format(ModuleName))
        endif

        foreach ShaderStem, ShaderProgram : ShaderPrograms
            ShaderTargets += custom_target(
                ModuleName + '_' + ShaderStem + '_cook',
                input : [ ShaderProgram.get('Vertex'), ShaderProgram.get('Pixel'), files(ForwardGlslPath) ],
                output : ModuleName + '_' + ShaderStem + '.cook',
                command : [
                    ShaderTestExe,
                    '--ForwardPath=' + ForwardGlslPath,
                    '--ProgramName=' + ShaderStem,
                    '--VertexPath=@INPUT0@',
                    '--PixelPath=@INPUT1@',
                    '--StampPath=@OUTPUT@',
                ],
                build_by_default : true,
            )
        endforeach

        ShaderManifestTargets += custom_target(
            ModuleName + 'ShaderManifest',
            input : [ ShaderManifestGenerator ] + ShaderFiles,
            output : ModuleName + 'ShaderManifest.cpp',
            command : [ PythonInterpreter, ShaderManifestGenerator, '--module', ModuleName, '--out', '@OUTPUT@', '--pairs', '[' + ','.join(ShaderPairParts) + ']' ],
            build_by_default : true,
        )
    endif

    if ModuleType == 'Executable'
        MainFilePath = RelPrivatePath / 'Main.cpp'
        MainSources = []
        LibrarySources = PrivateSources

        if FileSystem.is_file(MainFilePath)
            MainFile = files(MainFilePath)[0]
            foreach SourcePath : PrivateSources
                if SourcePath == MainFile
                    MainSources += SourcePath
                    LibrarySources = []
                    foreach OtherPath : PrivateSources
                        if OtherPath != SourcePath
                            LibrarySources += OtherPath
                        endif
                    endforeach
                endif
            endforeach
        endif

        if MainSources.length() == 0
            MainSources = PrivateSources
            LibrarySources = []
        endif

        if LibrarySources.length() > 0
            ModuleLibrary = static_library(
                ModuleName + 'Lib', LibrarySources + ResourceTargets + ShaderTargets,
                include_directories : IncludeDirectories,
                dependencies : TargetDependencies,
                cpp_args : CompileArguments,
                c_args : CompileArguments,
                install : false,
            )

            # The manifest unit lives only in the executable: in the split topology the
            # archive copy would be an unreferenced registrar the linker may drop or pull.
            ModuleTarget = executable(
                ModuleName, MainSources + ResourceTargets + ShaderTargets + ShaderManifestTargets,
                include_directories : IncludeDirectories,
                dependencies : TargetDependencies,
                link_with : ModuleLibrary,
                cpp_args : CompileArguments,
                c_args : CompileArguments,
                install : true,
            )
            ModuleDependency = declare_dependency(
                include_directories : PublicIncludeDirectories,
                link_with : ModuleLibrary,
                dependencies : ResolvedDependencies,
            )
        else
            ModuleTarget = executable(
                ModuleName, MainSources + ResourceTargets + ShaderTargets + ShaderManifestTargets,
                include_directories : IncludeDirectories,
                dependencies : TargetDependencies,
                cpp_args : CompileArguments,
                c_args : CompileArguments,
                install : true,
            )
            ModuleDependency = declare_dependency(
                include_directories : PublicIncludeDirectories,
                dependencies : ResolvedDependencies,
            )
        endif

    elif ModuleType == 'Game'
        GameMain = configure_file(
            input : meson.current_source_dir() / '..' / '..' / '..' / 'Scripts' / 'Meson' / 'GameMain.cpp.inl',
            output : ModuleName + 'Main.cpp',
            copy : true,
        )
        ModuleLibrary = static_library(
            ModuleName + 'Module', PrivateSources + ResourceTargets + ShaderTargets + ShaderManifestTargets,
            include_directories : IncludeDirectories,
            dependencies : TargetDependencies,
            cpp_args : CompileArguments,
            c_args : CompileArguments,
            install : false,
        )

        # Keep the bootstrap and shader manifest registrars in the executable, while
        # consumers of the public game API link only the objects they reference.
        ModuleTarget = executable(
            ModuleName, [ GameMain ] + ResourceTargets + ShaderTargets,
            include_directories : IncludeDirectories,
            dependencies : LinkedPluginDependencies + TargetDependencies,
            link_whole : ModuleLibrary,
            cpp_args : CompileArguments,
            c_args : CompileArguments,
            install : true,
        )
        ModuleDependency = declare_dependency(
            include_directories : PublicIncludeDirectories,
            link_with : ModuleLibrary,
            dependencies : ResolvedDependencies,
            compile_args : ModuleCompileArguments,
        )
        ModuleTestDependency = declare_dependency(
            include_directories : PublicIncludeDirectories,
            link_whole : ModuleLibrary,
            dependencies : LinkedPluginDependencies + TargetDependencies,
            compile_args : ModuleCompileArguments,
        )

    elif ModuleType == 'Plugin'
        ModuleTarget = static_library(
            ModuleName, PrivateSources + ResourceTargets + ShaderTargets + ShaderManifestTargets,
            include_directories : IncludeDirectories,
            dependencies : TargetDependencies,
            cpp_args : CompileArguments,
            c_args : CompileArguments,
            install : true,
        )
        ModuleDependency = declare_dependency(
            include_directories : PublicIncludeDirectories,
            link_with : ModuleTarget,
            dependencies : ResolvedDependencies,
        )
        WholeDependency = declare_dependency(
            include_directories : PublicIncludeDirectories,
            link_whole : ModuleTarget,
            dependencies : TargetDependencies,
        )
        # Everything a composition of this plugin needs: its requirements and, plugins being declared after theirs,
        # what those need in turn.
        AllRequiredPlugins = []
        foreach RequiredName : RequiredPlugins
            foreach TransitiveName : GlobalPluginRequirements.get(RequiredName) + [ RequiredName ]
                if not AllRequiredPlugins.contains(TransitiveName)
                    AllRequiredPlugins += TransitiveName
                endif
            endforeach
        endforeach
        RequiredDependencies = []
        foreach RequiredName : AllRequiredPlugins
            RequiredDependencies += GlobalPluginDependencies.get(RequiredName)
        endforeach
        ModuleTestDependency = declare_dependency(dependencies : [ WholeDependency ] + RequiredDependencies)
        GlobalPluginDependencies += { ModuleName : WholeDependency }
        GlobalPluginRequirements += { ModuleName : AllRequiredPlugins }

    elif ModuleType == 'SharedLibrary'
        ExportConfiguration = configuration_data()
        ExportConfiguration.set('MODULE', ModuleName.to_upper())

        configure_file(
            input : meson.current_source_dir() / '..' / '..' / '..' / 'Scripts' / 'Meson' / 'ExportTemplate.hpp.inl',
            output : '@0@Export.hpp'.format(ModuleName),
            configuration : ExportConfiguration,
        )

        ExportIncludeDirectories = include_directories('.')
        IncludeDirectories += ExportIncludeDirectories
        PublicIncludeDirectories += ExportIncludeDirectories
        BuildDefines = ['-D' + ModuleName.to_upper() + '_BUILD_SHARED']

        SharedLibraryInstallDir = OSName == 'windows' ? get_option('bindir') : []

        ModuleImpl = static_library(
            ModuleName + 'Impl', PrivateSources + ResourceTargets + ShaderTargets + ShaderManifestTargets,
            include_directories : IncludeDirectories,
            dependencies : TargetDependencies,
            cpp_args : CompileArguments + BuildDefines,
            c_args : CompileArguments + BuildDefines,
            pic : true,
            install : false,
        )
        ModuleTarget = shared_library(
            ModuleName,
            link_whole : ModuleImpl,
            include_directories : IncludeDirectories,
            dependencies : TargetDependencies,
            cpp_args : CompileArguments + BuildDefines,
            c_args : CompileArguments + BuildDefines,
            install : true,
            install_dir : SharedLibraryInstallDir,
        )

        if OSName == 'windows'
            RuntimeLibraries += [ModuleTarget]
        endif

        ModuleDependency = declare_dependency(
            include_directories : PublicIncludeDirectories,
            link_with : ModuleTarget,
            dependencies : ResolvedDependencies,
        )
        ModuleTestDependency = declare_dependency(
            include_directories : PublicIncludeDirectories,
            link_whole : ModuleImpl,
            dependencies : TargetDependencies,
        )

        if HasTestExclusions
            ModuleTestImpl = static_library(
                ModuleName + 'TestImpl', TestPrivateSources + ResourceTargets + ShaderTargets + ShaderManifestTargets,
                include_directories : IncludeDirectories,
                dependencies : TargetDependencies,
                cpp_args : CompileArguments + BuildDefines,
                c_args : CompileArguments + BuildDefines,
                pic : true,
                install : false,
            )
            ModuleTestDependency = declare_dependency(
                include_directories : PublicIncludeDirectories,
                link_whole : ModuleTestImpl,
                dependencies : TargetDependencies,
            )
        endif

    elif ModuleType == 'StaticLibrary'
        ModuleTarget = static_library(
            ModuleName, PrivateSources + ResourceTargets + ShaderTargets + ShaderManifestTargets,
            include_directories : IncludeDirectories,
            dependencies : TargetDependencies,
            cpp_args : CompileArguments,
            c_args : CompileArguments,
            install : true,
        )
        ModuleDependency = declare_dependency(
            include_directories : PublicIncludeDirectories,
            link_with : ModuleTarget,
            dependencies : ResolvedDependencies,
        )

    else
        error('Unknown module type: @0@'.format(ModuleType))
    endif

    if ModuleType == 'Executable' or ModuleType == 'StaticLibrary'
        ModuleTestDependency = ModuleDependency
    endif

    GlobalModules += { ModuleName : ModuleDependency }
    GlobalTestModules += { ModuleName : ModuleTestDependency }
    GlobalModuleTargets += { ModuleName : ModuleTarget }
endforeach

# The raster programs of the engine are cooked from the packaged tree, the one a launch reads, so a broken one fails
# the build instead of the session open. Any packaged shader may be included, so all of them are inputs.
if GlobalModuleTargets.has_key('ShadersTests')
    CookInputs = []
    foreach RelPath, PackagedFile : ExportedPackagedShaders
        CookInputs += PackagedFile
    endforeach
    foreach RelPath, PackagedFile : PrivatePackagedShaders
        CookInputs += PackagedFile
    endforeach
    custom_target(
        'EngineRasterShaders_cook',
        input : CookInputs,
        output : 'EngineRasterShaders.cook',
        command : [
            GlobalModuleTargets.get('ShadersTests'),
            '--RasterRoot=' + meson.current_build_dir(),
            '--StampPath=@OUTPUT@',
        ],
        depends : PackagedShaderTargets + PrivateShaderTargets,
        build_by_default : true,
    )
endif
