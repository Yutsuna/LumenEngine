/**
 * @file ShaderPrelude.cpp
 * @brief Implements version hoisting and define prelude construction.
 */

#include <Core/CoreDefinitions.hpp>

#include <Algo/ForEach.hpp>
#include <Algo/Sort.hpp>

#include <Templates/Pair.hpp>

#include <ShaderCompiler/Parser/ShaderLineScanner.hpp>
#include <ShaderCompiler/Parser/ShaderPrelude.hpp>

/**
 * Private
 */

namespace
{

Lumen::FString ExtractVersion ( const Lumen::FStringView InSource ) noexcept
{
    Lumen::FShaderLineScanner Scanner( InSource );

    /**
     * INFO: For each line
     */

    while ( not Scanner.AtEnd() )
    {
        const Lumen::FShaderLine Line = Scanner.ReadLine();

        /**
         * INFO: Check if it's a #version directive.
         */

        if ( Line.Directive and Line.Directive->Name == "version" )
        {
            return Lumen::FString( Line.Text ) + "\n";
        }
    }
    return {};
}

/* */

Lumen::FString BuildDefines ( const Lumen::FShaderCompilerEnvironment &InEnvironment ) noexcept
{
    Lumen::TVector<Lumen::TPair<Lumen::FString, Lumen::FString>> Definitions;
    Definitions.reserve( InEnvironment.Definitions.size() );

    /**
     * INFO: For each definition, add it to the vector.
     */

    Lumen::Algo::ForEach( InEnvironment.Definitions, [&Definitions] ( const auto &InDefinition ) noexcept
    {
        Definitions.emplace_back( InDefinition.first, InDefinition.second );
    } );

    /**
     * INFO: Then sort the vector by key.
     */

    Lumen::Algo::Sort( Definitions, [] ( const auto &InLeft, const auto &InRight ) noexcept -> Lumen::Bool
    {
        return InLeft.first < InRight.first;
    } );

    Lumen::FString Defines;
    Lumen::Algo::ForEach( Definitions, [&Defines] ( const auto &InDefinition ) noexcept
    {
        Defines += "#define ";
        Defines += InDefinition.first;
        Defines += ' ';
        Defines += InDefinition.second;
        Defines += '\n';
    } );
    return Defines;
}

} // namespace

/**
 * Public
 */

Lumen::FShaderPrelude Lumen::BuildShaderPrelude ( const FStringView InRootSource,
                                                  const FShaderCompilerEnvironment &InEnvironment ) noexcept
{
    FShaderPrelude Prelude;

    Prelude.Source      = ExtractVersion( InRootSource );
    Prelude.bHasVersion = not Prelude.Source.empty();
    Prelude.Source += BuildDefines( InEnvironment );
    return Prelude;
}
