/**
 * @file ShaderFacade.cpp
 * @brief Implements the shader compilation facade and its default services.
 */

#include <Filesystem/IFileSystem.hpp>

#include <ShaderCompiler/ShaderCompilerState.hpp>
#include <ShaderCompiler/ShaderMemoryCache.hpp>
#include <ShaderCompiler/ShaderSourceBackend.hpp>

/**
 * Public
 */

Lumen::Filesystem::IFileSystem &Lumen::FShaderCompilerConfig::GetFileSystem () const noexcept
{
    return FileSystem.IsValid() ? *FileSystem : Filesystem::GetDefaultFileSystem();
}

Lumen::TSharedPtr<Lumen::IShaderCompilerBackend> Lumen::MakeShaderSourceBackend () noexcept
{
    return TSharedPtr<IShaderCompilerBackend>( MakeShareable( new FShaderSourceBackend() ) );
}

Lumen::TSharedPtr<Lumen::IShaderCompileCache> Lumen::MakeShaderMemoryCache ( const USize InMaxEntries ) noexcept
{
    return TSharedPtr<IShaderCompileCache>( MakeShareable( new FShaderMemoryCache( InMaxEntries ) ) );
}

Lumen::FShaderCompiler::FShaderCompiler ( FShaderCompilerConfig InConfig ) noexcept
    : State( MakeUnique<FShaderCompilerState>( std::move( InConfig ) ) )
{
    /* */
}

Lumen::FShaderCompiler::~FShaderCompiler () noexcept = default;

Lumen::FShaderCompileResult Lumen::FShaderCompiler::Compile ( const FShaderCompileInput &InInput ) noexcept
{
    return State->Compile( InInput );
}

Lumen::FShaderCompileStats Lumen::FShaderCompiler::GetAggregateStats () const noexcept
{
    return State->GetAggregateStats();
}

void Lumen::FShaderCompiler::ClearCache () noexcept
{
    State->ClearCache();
}
