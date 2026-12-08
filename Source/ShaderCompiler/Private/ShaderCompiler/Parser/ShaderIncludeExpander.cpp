/**
 * @file ShaderIncludeExpander.cpp
 * @brief Implements recursive include expansion and located include diagnostics.
 */

#include <Core/CoreDefinitions.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>

#include <String/TextScanner.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <ShaderCompiler/Parser/ShaderIncludeExpander.hpp>
#include <ShaderCompiler/Parser/ShaderLineScanner.hpp>
#include <ShaderCompiler/Parser/ShaderParsing.hpp>
#include <ShaderCompiler/Parser/ShaderSourceLoader.hpp>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 MaxShaderIncludeDepth = 16U;
constexpr Lumen::UInt32 MaxShaderIncludeCount = 1024U;

} // namespace

/**
 * Public
 */

Lumen::FShaderIncludeExpander::FShaderIncludeExpander ( const FShaderCompileInput &InInput,
                                                        Filesystem::IFileSystem &InFileSystem,
                                                        FShaderPreprocessOutput &InOutOutput,
                                                        FShaderSourceEmitter &InOutEmitter ) noexcept
    : Input( InInput ), FileSystem( InFileSystem ), Output( InOutOutput ), Emitter( InOutEmitter )
{
    /* */
}

/* */

Lumen::FShaderCompileStatus Lumen::FShaderIncludeExpander::ExpandRoot ( const FStringView InSource,
                                                                        const FStringView InRootPath,
                                                                        const UInt32 InRootSourceId ) noexcept
{
    NextSourceId = InRootSourceId + 1U;
    Stack.push_back( { .Path = FString( InRootPath ), .Line = 0U } );
    LUMEN_TRY_EXPECT_ERROR( Expand( InSource, InRootSourceId, 0U ) );
    Stack.pop_back();
    return {};
}

/**
 * Private
 */

Lumen::FShaderCompileStatus
Lumen::FShaderIncludeExpander::Expand ( const FStringView InSource, const UInt32 InSourceId, const UInt32 InDepth ) noexcept
{
    LUMEN_ASSERT( not Stack.empty() );
    const USize FrameIndex = Stack.size() - 1U;

    FShaderLineScanner Scanner( InSource );

    /**
     * INFO: For each line in the shader source
     */

    while ( not Scanner.AtEnd() )
    {
        const FShaderLine Line = Scanner.ReadLine();
        Stack[FrameIndex].Line = Line.Line;

        if ( Line.Directive )
        {
            const FShaderDirective &Directive = *Line.Directive;

            /**
             *  INFO: Parse version directive
             *        #version
             */

            if ( Directive.Name == "version" )
            {
                if ( InDepth > 0U or bRootVersionConsumed )
                {
                    Output.Diagnostics.push_back(
                        MakeShaderDiagnostic( EShaderDiagnosticSeverity::Warning, EShaderIssueCode::PreprocessorError,
                                              "Ignored #version directive: only the first one of the root source is kept.",
                                              Stack[FrameIndex].Path, Line.Line ) );
                }
                else
                {
                    bRootVersionConsumed = true;
                }
                Emitter.EmitBlankLine();
                continue;
            }

            /**
             * INFO: Parse include directive
             *       #include ""
             *       #include <>
             */

            if ( Directive.Name == "include" )
            {
                if ( const TOptional<FStringView> IncludeName = ParseShaderInclude( Directive ) )
                {
                    LUMEN_TRY_EXPECT_ERROR( ExpandInclude( *IncludeName, InSourceId, Line.Line, InDepth ) );
                    continue;
                }

                /**
                 * INFO: A malformed include is not expanded; record it instead of dropping it silently.
                 */
                Output.Diagnostics.push_back( MakeShaderDiagnostic(
                    EShaderDiagnosticSeverity::Warning, EShaderIssueCode::PreprocessorError,
                    "Malformed #include directive; the line is left for the GLSL driver.", Stack[FrameIndex].Path, Line.Line ) );
            }

            /**
             * INFO: Parse other directives
             *       #pragma once
             *       #extension
             */

            if ( IsShaderPragmaOnce( Directive ) )
            {
                Output.Diagnostics.push_back(
                    MakeShaderDiagnostic( EShaderDiagnosticSeverity::Warning, EShaderIssueCode::PreprocessorError,
                                          "#pragma once is not honored by the GLSL driver; use #ifndef include guards.",
                                          Stack[FrameIndex].Path, Line.Line ) );
            }
        }

        Emitter.EmitLine( Line.Text );
    }
    return {};
}

/* */

Lumen::FShaderCompileStatus Lumen::FShaderIncludeExpander::ExpandInclude /**< NOLINT(misc-no-recursion) */
    ( const FStringView InIncludeName, const UInt32 InParentSourceId, const UInt32 InParentLine, const UInt32 InDepth ) noexcept
{
    /**
     * INFO: Check the include depth and count.
     */

    if ( InDepth + 1U > MaxShaderIncludeDepth )
    {
        return MakeUnexpected( MakeLocatedError( EShaderIssueCode::IncludeDepthExceeded,
                                                 "Shader #include nesting exceeds the allowed depth: ", InIncludeName ) );
    }

    /**
     * INFO: Check for cyclic includes.
     */

    if ( IncludeCount >= MaxShaderIncludeCount )
    {
        return MakeUnexpected( MakeLocatedError( EShaderIssueCode::IncludeDepthExceeded,
                                                 "Shader expands too many #include directives: ", InIncludeName ) );
    }
    ++IncludeCount;

    /**
     * INFO: Load the shader source for the given include name.
     */

    const FString &Path      = Stack.back().Path;
    FShaderLoadResult Loaded = LoadShaderSource( Input.Environment, FileSystem, InIncludeName, Path, Input.IncludeDirectories );

    if ( not Loaded ) [[unlikely]]
    {
        FShaderCompileError Error = std::move( Loaded ).Error();
        if ( Error.Code == EShaderIssueCode::SourceNotFound )
        {
            Error = MakeShaderError( EShaderIssueCode::IncludeNotFound, "Shader #include was not found: ", InIncludeName );
        }
        AttachLocation( Error );
        return MakeUnexpected( std::move( Error ) );
    }

    /**
     * INFO: Check for cyclic includes.
     */

    const FShaderSourceFile &File = Loaded->File;
    if ( Algo::AnyOf( Stack, [&File] ( const FIncludeFrame &InFrame ) noexcept -> Bool
    {
        return InFrame.Path == File.ResolvedPath;
    } ) )
    {
        return MakeUnexpected( MakeLocatedError( EShaderIssueCode::IncludeCycle, "Cyclic shader include: ", File.ResolvedPath ) );
    }

    /**
     * INFO: No name-based deduplication. The driver evaluates include guards,
     *       so inactive and active occurrences of the same file are both emitted.
     */

    const FString Normalized = NormalizeNewlines( File.Text );
    Output.IncludeMap.insert_or_assign( File.ResolvedPath, Normalized );
    if ( not Loaded->bVirtual and not Algo::AnyOf( Output.Dependencies, [&File] ( const FString &InDependency ) noexcept -> Bool
    {
        return InDependency == File.ResolvedPath;
    } ) )
    {
        Output.Dependencies.push_back( File.ResolvedPath );
    }

    /**
     * INFO: Emit the source for the include.
     */

    const UInt32 SourceId = NextSourceId++;
    Output.SourceStringTable.emplace( SourceId, File.ResolvedPath );
    Emitter.BeginSource( SourceId );

    Stack.push_back( { .Path = File.ResolvedPath, .Line = 0U } );
    LUMEN_TRY_EXPECT_ERROR( Expand( Normalized, SourceId, InDepth + 1U ) );
    Stack.pop_back();

    Emitter.ResumeSource( InParentSourceId, InParentLine + 1U );

    return {};
}

/* */

void Lumen::FShaderIncludeExpander::AttachLocation ( FShaderCompileError &InOutError ) const noexcept
{
    if ( Stack.empty() )
    {
        return;
    }

    /**
     * INFO: Allocate space for located diagnostics.
     */

    TVector<FShaderDiagnostic> Located;
    Located.reserve( Stack.size() + InOutError.Diagnostics.size() );

    /**
     * INFO: Move the located diagnostics into the error object.
     */

    const FIncludeFrame &Top = Stack.back();
    const FString &Path      = Top.Path;
    const UInt32 Line        = Top.Line;

    Located.push_back(
        MakeShaderDiagnostic( EShaderDiagnosticSeverity::Error, InOutError.Code, InOutError.Message, Path, Line ) );
    for ( USize Index = Stack.size() - 1U; Index > 0U; --Index )
    {
        const FIncludeFrame &Frame = Stack[Index - 1U];
        Located.push_back( MakeShaderDiagnostic( EShaderDiagnosticSeverity::Info, EShaderIssueCode::None, "Included from here.",
                                                 Frame.Path, Frame.Line ) );
    }

    /**
     * INFO: Move the located diagnostics into the error object.
     */

    Algo::ForEach( InOutError.Diagnostics, [&Located] ( FShaderDiagnostic &InDiagnostic ) noexcept
    {
        Located.push_back( std::move( InDiagnostic ) );
    } );
    InOutError.Diagnostics = std::move( Located );
}

/* */

Lumen::FShaderCompileError Lumen::FShaderIncludeExpander::MakeLocatedError ( const EShaderIssueCode InCode,
                                                                             const FStringView InMessage,
                                                                             const FStringView InSubject ) const noexcept
{
    FShaderCompileError Error = MakeShaderError( InCode, InMessage, InSubject );
    AttachLocation( Error );
    return Error;
}
