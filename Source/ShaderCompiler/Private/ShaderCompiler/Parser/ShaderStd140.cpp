/**
 * @file ShaderStd140.cpp
 * @brief Implements the std140 layout table.
 */

#include <Core/CoreDefinitions.hpp>

#include <ShaderCompiler/Parser/ShaderStd140.hpp>

/**
 * Private
 */

namespace
{

struct FStd140Type final
{
    Lumen::FStringView Name;
    Lumen::FStd140Layout Layout;
};

constexpr FStd140Type Std140Types[] = {
    { .Name = "float", .Layout = { .Alignment = 4U, .Size = 4U } },
    { .Name = "int", .Layout = { .Alignment = 4U, .Size = 4U } },
    { .Name = "uint", .Layout = { .Alignment = 4U, .Size = 4U } },
    { .Name = "bool", .Layout = { .Alignment = 4U, .Size = 4U } },
    { .Name = "vec2", .Layout = { .Alignment = 8U, .Size = 8U } },
    { .Name = "ivec2", .Layout = { .Alignment = 8U, .Size = 8U } },
    { .Name = "uvec2", .Layout = { .Alignment = 8U, .Size = 8U } },
    { .Name = "bvec2", .Layout = { .Alignment = 8U, .Size = 8U } },
    { .Name = "vec3", .Layout = { .Alignment = 16U, .Size = 12U } },
    { .Name = "ivec3", .Layout = { .Alignment = 16U, .Size = 12U } },
    { .Name = "uvec3", .Layout = { .Alignment = 16U, .Size = 12U } },
    { .Name = "bvec3", .Layout = { .Alignment = 16U, .Size = 12U } },
    { .Name = "vec4", .Layout = { .Alignment = 16U, .Size = 16U } },
    { .Name = "ivec4", .Layout = { .Alignment = 16U, .Size = 16U } },
    { .Name = "uvec4", .Layout = { .Alignment = 16U, .Size = 16U } },
    { .Name = "bvec4", .Layout = { .Alignment = 16U, .Size = 16U } },
    { .Name = "mat2", .Layout = { .Alignment = 16U, .Size = 32U } },
    { .Name = "mat2x2", .Layout = { .Alignment = 16U, .Size = 32U } },
    { .Name = "mat3", .Layout = { .Alignment = 16U, .Size = 48U } },
    { .Name = "mat3x3", .Layout = { .Alignment = 16U, .Size = 48U } },
    { .Name = "mat4", .Layout = { .Alignment = 16U, .Size = 64U } },
    { .Name = "mat4x4", .Layout = { .Alignment = 16U, .Size = 64U } },
};

} // namespace

/**
 * Public
 */

Lumen::TOptional<Lumen::FStd140Layout> Lumen::GetStd140Layout ( const FStringView InType ) noexcept
{
    for ( const FStd140Type &Entry : Std140Types )
    {
        if ( Entry.Name == InType )
        {
            return TOptional<FStd140Layout>( Entry.Layout );
        }
    }
    return {};
}
