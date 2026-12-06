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
    /**
     * INFO: Load root source, normalize newlines and build prelude to detect directives
     */

    LUMEN_EXPECT( Context, LoadRootContext( InInput, InFileSystem ) );

    /**
     * INFO: Populate output with normalized source and prelude
     */

    FShaderPreprocessOutput Output;

    PopulateRootOutput( Output, Context );

    /**
     * INFO: Detect missing version directive and emit diagnostic if in strict mode
     */

    LUMEN_TRY_EXPECT_ERROR( ValidateVersionDirective( Output, Context, InInput ) );

    /**
     * INFO: Expand root source into output
     */

    LUMEN_TRY_EXPECT_ERROR( EmitExpandedSource( Output, std::move( Context ), InInput, InFileSystem ) );
    return Output;
}

/**
 * Private
 */

Lumen::FShaderPreprocessExpected<Lumen::FShaderPreprocessor::FRootSourceContext>
Lumen::FShaderPreprocessor::LoadRootContext ( const FShaderCompileInput &InInput,
                                              Filesystem::IFileSystem &InFileSystem ) const noexcept
{
    /**
     * INFO: Load root source from disk or virtual storage
     */

    LUMEN_EXPECT( Root, LoadShaderSource( InInput.Environment, InFileSystem, InInput.VirtualSourceFile, FStringView(),
                                          InInput.IncludeDirectories ) );

    /**
     * INFO: Normalize newlines and build the prelude before moving the loaded root.
     */

    FString Normalized         = NormalizeNewlines( Root.File.Text );
    FShaderPrelude Prelude     = BuildShaderPrelude( Normalized, InInput.Environment );
    FRootSourceContext Context = {
        .Root       = std::move( Root ),
        .Normalized = std::move( Normalized ),
        .Prelude    = std::move( Prelude ),
    };

    return Context;
}

/* */

void Lumen::FShaderPreprocessor::PopulateRootOutput ( FShaderPreprocessOutput &InOutOutput,
                                                      const FRootSourceContext &InContext ) const noexcept
{
    /**
     * INFO: Map resolved path to normalized text and register source string numbers
     */

    InOutOutput.IncludeMap.insert_or_assign( InContext.Root.File.ResolvedPath, InContext.Normalized );
    InOutOutput.SourceStringTable.emplace( PreludeSourceId, FString( "<prelude>" ) );
    InOutOutput.SourceStringTable.emplace( RootSourceId, InContext.Root.File.ResolvedPath );

    if ( not InContext.Root.bVirtual )
    {
        InOutOutput.Dependencies.push_back( InContext.Root.File.ResolvedPath );
    }
}

/* */

Lumen::FShaderPreprocessExpected<void> Lumen::FShaderPreprocessor::ValidateVersionDirective (
    FShaderPreprocessOutput &InOutOutput, const FRootSourceContext &InContext, const FShaderCompileInput &InInput ) const noexcept
{
    if ( InContext.Prelude.bHasVersion )
    {
        return {};
    }

    /**
     * INFO: Emit diagnostic; a hard error when compiling in strict mode
     */

    const Bool bStrict                       = HasAnyFlags( InInput.Flags, EShaderCompileFlags::StrictMode );
    const EShaderDiagnosticSeverity Severity = bStrict ? EShaderDiagnosticSeverity::Error : EShaderDiagnosticSeverity::Warning;
    FShaderDiagnostic Missing = MakeShaderDiagnostic( Severity, EShaderIssueCode::PreprocessorError,
                                                      "Shader root has no #version directive; the driver assumes GLSL 1.10.",
                                                      InContext.Root.File.ResolvedPath, 1U );
    if ( bStrict )
    {
        FShaderCompileError Error = MakeShaderError( EShaderIssueCode::PreprocessorError, Missing.Message );
        Error.Diagnostics.push_back( std::move( Missing ) );
        return MakeUnexpected( std::move( Error ) );
    }
    InOutOutput.Diagnostics.push_back( std::move( Missing ) );
    return {};
}

/* */

Lumen::FShaderPreprocessExpected<void>
Lumen::FShaderPreprocessor::EmitExpandedSource ( FShaderPreprocessOutput &InOutOutput,
                                                 FRootSourceContext InContext,
                                                 const FShaderCompileInput &InInput,
                                                 Filesystem::IFileSystem &InFileSystem ) const noexcept
{
    /**
     * INFO: Populate output with normalized source and prelude
     */

    InOutOutput.Source = std::move( InContext.Prelude.Source );
    InOutOutput.Source.reserve( InOutOutput.Source.size() + InContext.Normalized.size() );
    FShaderSourceEmitter Emitter( InOutOutput.Source, HasAnyFlags( InInput.Flags, EShaderCompileFlags::LineDirectives ) );
    Emitter.BeginSource( RootSourceId );

    /**
     * INFO: Expand root source into output
     */

    FShaderIncludeExpander Expander( InInput, InFileSystem, InOutOutput, Emitter );
    LUMEN_TRY_EXPECT_ERROR( Expander.ExpandRoot( InContext.Normalized, InContext.Root.File.ResolvedPath, RootSourceId ) );
    return {};
}
