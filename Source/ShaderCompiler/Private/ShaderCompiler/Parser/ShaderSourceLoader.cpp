/**
 * @file ShaderSourceLoader.cpp
 * @brief Implements unified shader source loading.
 */

#include <Core/CoreDefinitions.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/FilesystemUtils.hpp>
#include <Templates/Optional.hpp>

#include <ShaderCompiler/Parser/ShaderSourceLoader.hpp>

/**
 * Public
 */

Lumen::FShaderLoadResult Lumen::LoadShaderSource ( const FShaderCompilerEnvironment &InEnvironment,
                                                   Filesystem::IFileSystem &InFileSystem,
                                                   const FStringView InName,
                                                   const FStringView InParent,
                                                   const TSpan<const FString> InRoots ) noexcept
{
    const FString Name( InName );
    using FIterator         = TMap<FString, FString>::const_iterator;
    const FIterator Overlay = InEnvironment.VirtualIncludes.find( Name );

    /**
     * INFO: Check if the shader source is a virtual include overlay.
     */

    if ( Overlay != InEnvironment.VirtualIncludes.end() )
    {
        return FShaderLoadedSource{
            .File     = FShaderSourceFile{ .ResolvedPath = Name, .Text = Overlay->second },
            .bVirtual = true,
        };
    }

    /**
     * INFO: Resolve the shader source path and read the contents.
     */

    LUMEN_OPTIONAL_AS( Resolved, Filesystem::ResolveExistingPath( InFileSystem, InName, InParent, InRoots ),
                       MakeShaderError( EShaderIssueCode::SourceNotFound, "Shader source was not found: ", InName ) );
    LUMEN_EXPECT_AS( Text, Filesystem::FFile::ReadAllText( InFileSystem, Resolved ),
                     MakeShaderError( EShaderIssueCode::SourceNotFound, "Unable to read shader source: ", Resolved.ToString() ) );

    /**
     * INFO: Return the shader source as a non-virtual file.
     */

    return FShaderLoadedSource{
        .File     = FShaderSourceFile{ .ResolvedPath = Resolved.ToString(), .Text = std::move( Text ) },
        .bVirtual = false,
    };
}
