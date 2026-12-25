/**
 * @file TriangleProgram.hpp
 * @brief The Triangle program the shader service tests load from memory: its sources, manifest and provider configuration.
 */

#pragma once

#include <Filesystem/MemoryFileSystem.hpp>

#include <Engine/Modules/EngineShaderModule.hpp>
#include <Memory/SharedPtr.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace Tests
{

    [[nodiscard]] inline FString TriangleVertexText () noexcept
    {
        return "#version 460 core\n"
               "layout( std140, binding = 0 ) uniform LumenForward\n"
               "{\n"
               "    mat4 View;\n"
               "    mat4 Projection;\n"
               "    mat4 World;\n"
               "} Frame;\n"
               "layout( location = 0 ) in vec3 InPosition;\n"
               "layout( location = 1 ) in vec3 InColor;\n"
               "layout( location = 0 ) out vec3 Color;\n"
               "void main() { gl_Position = Frame.Projection * Frame.View * Frame.World * vec4( InPosition, 1.0 ); Color = "
               "InColor; }\n";
    }

    [[nodiscard]] inline FString TrianglePixelText () noexcept
    {
        return "#version 460 core\n"
               "layout( location = 0 ) in vec3 Color;\n"
               "layout( location = 0 ) out vec4 OutColor;\n"
               "void main() { OutColor = vec4( Color, 1.0 ); }\n";
    }

    [[nodiscard]] inline Runtime::FEngineShaderModule::FConfig
    MakeProviderConfig ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem ) noexcept
    {
        Runtime::FEngineShaderModule::FConfig Config;
        Config.FileSystem  = StaticCastSharedPtr<Filesystem::IFileSystem>( InFileSystem );
        Config.SearchRoots = { "Shaders" };
        return Config;
    }

    [[nodiscard]] inline FShaderManifest MakeTriangleManifest () noexcept
    {
        FShaderManifest Manifest;
        Manifest.OwnerModule = "TriangleGame";
        Manifest.Entries.push_back( FShaderManifestEntry{
            .Name = "Triangle", .VertexFile = "TriangleGame/Triangle.vert", .PixelFile = "TriangleGame/Triangle.frag" } );
        return Manifest;
    }

    inline void AddTriangleFiles ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem ) noexcept
    {
        InFileSystem->AddFile( "Shaders/TriangleGame/Triangle.vert", TriangleVertexText() );
        InFileSystem->AddFile( "Shaders/TriangleGame/Triangle.frag", TrianglePixelText() );
    }

    /**
     * @struct FTriangleShaderService
     * @brief A started shader provider that serves the Triangle program.
     */
    struct FTriangleShaderService final
    {
        TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
        Runtime::FEngineShaderModule Provider;

        explicit FTriangleShaderService ( Runtime::FEngineBus &InBus ) : Provider( InBus, MakeProviderConfig( FileSystem ) )
        {
            AddTriangleFiles( FileSystem );
            LUMEN_CHECK_HAS_VALUE( Provider.AddManifest( MakeTriangleManifest() ) );
            LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );
        }
    };

} // namespace Tests

} // namespace Lumen
