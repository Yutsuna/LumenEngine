/**
 * @file ShaderPreprocessor.cpp
 * @brief Coordinates source loading, prelude injection and include expansion.
 */

#include <Core/CoreDefinitions.hpp>

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

#include <Templates/Expected.hpp>

#include <ShaderCompiler/Parser/ShaderIncludeExpander.hpp>
#include <ShaderCompiler/Parser/ShaderPrelude.hpp>
#include <ShaderCompiler/Parser/ShaderPreprocessor.hpp>
#include <ShaderCompiler/Parser/ShaderSourceEmitter.hpp>
#include <ShaderCompiler/Parser/ShaderSourceLoader.hpp>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 PreludeSourceId = 0U;
constexpr Lumen::UInt32 RootSourceId    = 1U;

} // namespace

/**
 * Public
 */

Lumen::FShaderPreprocessResult Lumen::FShaderPreprocessor::Run ( const FShaderCompileInput &InInput,
                                                                 Filesystem::IFileSystem &InFileSystem ) const noexcept
{
    LUMEN_EXPECT( Root, LoadShaderSource( InInput.Environment, InFileSystem, InInput.VirtualSourceFile, FStringView(),
                                          InInput.IncludeDirectories ) );

    /**
     * INFO: Normalize newlines and build prelude to detect directives
     */

    const FString Normalized = NormalizeNewlines( Root.File.Text );
    FShaderPrelude Prelude   = BuildShaderPrelude( Normalized, InInput.Environment );

    /**
     * INFO: Populate output with normalized source and prelude
     */

    FShaderPreprocessOutput Output;

    Output.IncludeMap.insert_or_assign( Root.File.ResolvedPath, Normalized );
    Output.SourceStringTable.emplace( PreludeSourceId, FString( "<prelude>" ) );
    Output.SourceStringTable.emplace( RootSourceId, Root.File.ResolvedPath );
    if ( not Root.bVirtual )
    {
        Output.Dependencies.push_back( Root.File.ResolvedPath );
    }

    /**
     * INFO: Detect missing version directive and emit diagnostic if in strict mode
     */

    if ( not Prelude.bHasVersion )
    {
        const Bool bStrict = HasAnyFlags( InInput.Flags, EShaderCompileFlags::StrictMode );
        const EShaderDiagnosticSeverity Severity =
            bStrict ? EShaderDiagnosticSeverity::Error : EShaderDiagnosticSeverity::Warning;
        FShaderDiagnostic Missing = MakeShaderDiagnostic( Severity, EShaderIssueCode::PreprocessorError,
                                                          "Shader root has no #version directive; the driver assumes GLSL 1.10.",
                                                          Root.File.ResolvedPath, 1U );
        if ( bStrict )
        {
            FShaderCompileError Error = MakeShaderError( EShaderIssueCode::PreprocessorError, Missing.Message );
            Error.Diagnostics.push_back( std::move( Missing ) );
            return MakeUnexpected( std::move( Error ) );
        }
        Output.Diagnostics.push_back( std::move( Missing ) );
    }

    /**
     * INFO: Populate output with normalized source and prelude
     */

    Output.Source = std::move( Prelude.Source );
    Output.Source.reserve( Output.Source.size() + Normalized.size() );
    FShaderSourceEmitter Emitter( Output.Source, HasAnyFlags( InInput.Flags, EShaderCompileFlags::LineDirectives ) );
    Emitter.BeginSource( RootSourceId );

    /**
     * INFO: Expand root source into output
     */

    FShaderIncludeExpander Expander( InInput, InFileSystem, Output, Emitter );
    LUMEN_TRY_EXPECT_ERROR( Expander.ExpandRoot( Normalized, Root.File.ResolvedPath, RootSourceId ) );
    return Output;
}
