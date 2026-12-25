/**
 * @file ShaderProgramLoaderState.hpp
 * @brief Private state of the declarative shader program loader.
 */

#pragma once

#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <ShaderCompiler/ShaderCompiler.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <String/String.hpp>

#include <Templates/Map.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @struct TLoadedShaderSet
 * @brief One registered shader set and the sources it was compiled from.
 */
template <typename TShaderSet> struct TLoadedShaderSet final
{
    TSharedPtr<const TShaderSet> ShaderSet;
    TVector<FString> Dependencies;
};

/**
 * @class FShaderProgramLoaderState
 * @brief Private state of the declarative shader program loader.
 */
class FShaderProgramLoaderState final
{
public:

    FShaderCompilerConfig CompilerConfig;
    TUniquePtr<FShaderCompiler> Compiler;
    FShaderCompilerEnvironment Environment;
    TVector<FString> SearchRoots;
    TMap<FString, TLoadedShaderSet<FRenderShaderSet>> Programs;
    TMap<FString, TLoadedShaderSet<FRenderRasterShaderSet>> RasterPrograms;
    TMap<FString, TLoadedShaderSet<FRenderPathTracingShaderSet>> PathTracingPrograms;
};

} // namespace Lumen
