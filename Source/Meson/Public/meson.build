#{
# Source/Meson/Public/meson.build
# Exposes each module's Public/ directory as an include directory.
#
# Reads  : ModuleDefinitions
# Writes : PublicIncludes
#}

foreach ModuleDefinition : ModuleDefinitions
    ModuleName = ModuleDefinition.get('Name')
    ModuleSourceDirRel = ModuleDefinition.get('SourceDirRel')
    PublicDirectory = ModuleDefinition.get('Public', 'Public')

    PublicPath = SourceRoot / ModuleSourceDirRel / PublicDirectory
    RelPublicPath = FileSystem.relative_to(PublicPath, meson.current_source_dir())

    IncludeDirectories = []

    if FileSystem.is_dir(PublicPath)
        IncludeDirectories += include_directories(RelPublicPath)
    endif

    PublicIncludes += { ModuleName : IncludeDirectories }
endforeach