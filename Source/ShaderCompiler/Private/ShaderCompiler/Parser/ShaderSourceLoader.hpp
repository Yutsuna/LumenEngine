/**
 * @file ShaderSourceLoader.hpp
 * @brief Unified shader source loading: virtual includes first, filesystem fallback.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Templates/Expected.hpp>

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

/**
 * @struct FShaderLoadedSource
 * @brief A loaded shader source and whether it came from a virtual include.
 */
struct FShaderLoadedSource final
{
    FShaderSourceFile File;
    Bool bVirtual = false;
};

using FShaderLoadResult = TExpected<FShaderLoadedSource, FShaderCompileError>;

/**
 * @brief Loads one shader source by name: virtual include overlay, then filesystem resolution.
 *
 * @param InEnvironment Compiler environment holding the virtual include overlay.
 * @param InFileSystem Core filesystem used when no overlay matches.
 * @param InName Requested source name (root file or #include target).
 * @param InParent Resolved path of the including file; empty for the root.
 * @param InRoots Search directories for relative resolution.
 *
 * @return The source text, its resolved path and its provenance.
 */
[[nodiscard]] FShaderLoadResult LoadShaderSource ( const FShaderCompilerEnvironment &InEnvironment,
                                                   Filesystem::IFileSystem &InFileSystem,
                                                   FStringView InName,
                                                   FStringView InParent,
                                                   TSpan<const FString> InRoots ) noexcept;

} // namespace Lumen
