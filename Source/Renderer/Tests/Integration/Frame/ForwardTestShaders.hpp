/**
 * @file ForwardTestShaders.hpp
 * @brief Source-format forward shader set shared by the real-device renderer tests.
 */

#pragma once

#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/** @brief Copies GLSL text into the byte payload of a Source-format shader set. */
[[nodiscard]] inline TVector<Byte> MakeSourceBytes ( const FStringView InSource ) noexcept
{
    return { reinterpret_cast<const Byte *>( InSource.data() ),
             reinterpret_cast<const Byte *>( InSource.data() + InSource.size() ) };
}

/** @brief Forward program matching FForwardInlineConstants: position + colour in, vertex colour out. */
[[nodiscard]] inline FRenderShaderSet MakeTriangleShaders () noexcept
{
    constexpr FStringView Vertex = R"(#version 460 core
layout( std140, binding = 0 ) uniform LumenForward
{
    mat4 View;
    mat4 Projection;
    mat4 World;
} Frame;
layout( location = 0 ) in vec3 InPosition;
layout( location = 1 ) in vec3 InColor;
layout( location = 0 ) out vec3 Color;
void main ()
{
    gl_Position = Frame.Projection * Frame.View * Frame.World * vec4( InPosition, 1.0 );
    Color = InColor;
}
)";
    constexpr FStringView Pixel  = R"(#version 460 core
layout( location = 0 ) in vec3 Color;
layout( location = 0 ) out vec4 OutColor;
void main ()
{
    OutColor = vec4( Color, 1.0 );
}
)";
    return { .VertexBytecode   = MakeSourceBytes( Vertex ),
             .PixelBytecode    = MakeSourceBytes( Pixel ),
             .VertexEntryPoint = "main",
             .PixelEntryPoint  = "main",
             .Format           = ERenderShaderFormat::Source };
}

} // namespace Lumen
