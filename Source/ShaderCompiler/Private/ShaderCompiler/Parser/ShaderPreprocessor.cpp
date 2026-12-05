/**
 * @file ShaderPreprocessor.cpp
 * @brief Implements include expansion, define prelude injection and #line mapping.
 */

#include <Core/CoreDefinitions.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>

#include <String/StringUtils.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <ShaderCompiler/Parser/ShaderLineScanner.hpp>
#include <ShaderCompiler/Parser/ShaderParsing.hpp>
#include <ShaderCompiler/Parser/ShaderPrelude.hpp>
#include <ShaderCompiler/Parser/ShaderPreprocessor.hpp>
#include <ShaderCompiler/Parser/ShaderSourceLoader.hpp>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 MaxShaderIncludeDepth = 16U;
constexpr Lumen::UInt32 MaxShaderIncludeCount = 1024U;
constexpr Lumen::UInt32 PreludeSourceId       = 0U;
constexpr Lumen::UInt32 RootSourceId          = 1U;

/** @brief One file currently being expanded; Line is the line being processed in that file. */
struct FIncludeFrame final
{
    Lumen::FString Path;
    Lumen::UInt32 Line = 0U;
};

/* */

/**
 * @class FShaderSourceEmiter
 * @brief Writes expanded source text; #line directives are emitted only when requested.
 */
class FShaderSourceEmiter final
{
public:

    FShaderSourceEmiter ( Lumen::FString &InOutSource, const Lumen::Bool bInLineDirectives ) noexcept
        : Source( InOutSource ), bLineDirectives( bInLineDirectives )
    {
        /* */
    }

    /* */

    void EmitLine ( const Lumen::FStringView InLine ) noexcept
    {
        Source.append( InLine.data(), InLine.size() );
        Source.push_back( '\n' );
    }

    /* */

    void EmitBlankLine () noexcept
    {
        Source.push_back( '\n' );
    }

    /* */

    /** @brief The next output line is line 1 of source string InSourceId. */
    void BeginSource ( const Lumen::UInt32 InSourceId ) noexcept
    {
        EmitLineDirective( 1U, InSourceId );
    }

    /* */

    /** @brief The next output line is line InLine of source string InSourceId. */
    void ResumeSource ( const Lumen::UInt32 InSourceId, const Lumen::UInt32 InLine ) noexcept
    {
        EmitLineDirective( InLine, InSourceId );
    }

    /* */

private:

    void EmitLineDirective ( const Lumen::UInt32 InLine, const Lumen::UInt32 InSourceId ) noexcept
    {
        if ( not bLineDirectives )
        {
            return;
        }
        Source += "#line ";
        Source += Lumen::ToString( static_cast<Lumen::UInt64>( InLine ) );
        Source += ' ';
        Source += Lumen::ToString( static_cast<Lumen::UInt64>( InSourceId ) );
        Source += '\n';
    }

private:

    Lumen::FString &Source;
    Lumen::Bool bLineDirectives;
};

/* */

/** @brief Prepends the failing file/line and one "included from" entry per parent frame. */
void AttachLocation ( const Lumen::TVector<FIncludeFrame> &InStack, Lumen::FShaderCompileError &InOutError ) noexcept
{
    if ( InStack.empty() )
    {
        return;
    }
    Lumen::TVector<Lumen::FShaderDiagnostic> Located;
    Located.reserve( InStack.size() + InOutError.Diagnostics.size() );

    const FIncludeFrame &Top = InStack.back();
    Located.push_back( Lumen::MakeShaderDiagnostic( Lumen::EShaderDiagnosticSeverity::Error, InOutError.Code, InOutError.Message,
                                                    Top.Path, Top.Line ) );
    for ( Lumen::USize Index = InStack.size() - 1U; Index > 0U; --Index )
    {
        const FIncludeFrame &Frame = InStack[Index - 1U];
        Located.push_back( Lumen::MakeShaderDiagnostic( Lumen::EShaderDiagnosticSeverity::Info, Lumen::EShaderIssueCode::None,
                                                        "Included from here.", Frame.Path, Frame.Line ) );
    }
    Lumen::Algo::ForEach( InOutError.Diagnostics, [&Located] ( Lumen::FShaderDiagnostic &InDiagnostic ) noexcept
    {
        Located.push_back( std::move( InDiagnostic ) );
    } );
    InOutError.Diagnostics = std::move( Located );
}

/* */

Lumen::FShaderCompileError MakeLocatedError ( const Lumen::TVector<FIncludeFrame> &InStack,
                                              const Lumen::EShaderIssueCode InCode,
                                              const Lumen::FStringView InMessage,
                                              const Lumen::FStringView InSubject ) noexcept
{
    Lumen::FShaderCompileError Error = Lumen::MakeShaderError( InCode, InMessage, InSubject );
    AttachLocation( InStack, Error );
    return Error;
}

} // namespace

/**
 * Private
 */

/** @brief Mutable state of one preprocessing run; keeps the preprocessor itself stateless and reentrant. */
struct Lumen::FShaderPreprocessor::FExpansion final
{
    const FShaderCompileInput &Input;
    Filesystem::IFileSystem &FileSystem;
    FShaderPreprocessOutput &Output;
    FShaderSourceEmiter Emitter;
    TVector<FIncludeFrame> Stack;
    UInt32 NextSourceId       = RootSourceId + 1U;
    UInt32 IncludeCount       = 0U;
    Bool bRootVersionConsumed = false;
};

/**
 * Public
 */

Lumen::FShaderPreprocessResult Lumen::FShaderPreprocessor::Run ( const FShaderCompileInput &InInput,
                                                                 Filesystem::IFileSystem &InFileSystem ) const noexcept
{
    FShaderPreprocessOutput Output;
    LUMEN_EXPECT( Root, LoadShaderSource( InInput.Environment, InFileSystem, InInput.VirtualSourceFile, FStringView(),
                                          InInput.IncludeDirectories ) );

    const FString Normalized = NormalizeNewlines( Root.File.Text );
    FShaderPrelude Prelude   = BuildShaderPrelude( Normalized, InInput.Environment );

    Output.IncludeMap.insert_or_assign( Root.File.ResolvedPath, Normalized );
    Output.SourceStringTable.emplace( PreludeSourceId, FString( "<prelude>" ) );
    Output.SourceStringTable.emplace( RootSourceId, Root.File.ResolvedPath );
    if ( not Root.bVirtual )
    {
        Output.Dependencies.push_back( Root.File.ResolvedPath );
    }

    if ( not Prelude.bHasVersion )
    {
        const Bool bStrict        = HasAnyFlags( InInput.Flags, EShaderCompileFlags::StrictMode );
        FShaderDiagnostic Missing = MakeShaderDiagnostic(
            bStrict ? EShaderDiagnosticSeverity::Error : EShaderDiagnosticSeverity::Warning, EShaderIssueCode::PreprocessorError,
            "Shader root has no #version directive; the driver assumes GLSL 1.10.", Root.File.ResolvedPath, 1U );
        if ( bStrict )
        {
            FShaderCompileError Error = MakeShaderError( EShaderIssueCode::PreprocessorError, Missing.Message );
            Error.Diagnostics.push_back( std::move( Missing ) );
            return MakeUnexpected( std::move( Error ) );
        }
        Output.Diagnostics.push_back( std::move( Missing ) );
    }

    Output.Source = std::move( Prelude.Source );
    FExpansion Expansion{
        .Input        = InInput,
        .FileSystem   = InFileSystem,
        .Output       = Output,
        .Emitter      = FShaderSourceEmiter( Output.Source, HasAnyFlags( InInput.Flags, EShaderCompileFlags::LineDirectives ) ),
        .Stack        = {},
        .NextSourceId = RootSourceId + 1U,
        .IncludeCount = 0U,
        .bRootVersionConsumed = false,
    };
    Expansion.Emitter.BeginSource( RootSourceId );
    Expansion.Stack.push_back( FIncludeFrame{ .Path = Root.File.ResolvedPath, .Line = 0U } );
    LUMEN_TRY_EXPECT_ERROR( Expand( Expansion, Normalized, RootSourceId, 0U ) );
    return Output;
}

/**
 * Private
 */

Lumen::FShaderCompileStatus Lumen::FShaderPreprocessor::Expand ( FExpansion &InOutExpansion,
                                                                 const FStringView InSource,
                                                                 const UInt32 InSourceId,
                                                                 const UInt32 InDepth ) const noexcept
{
    LUMEN_ASSERT( not InOutExpansion.Stack.empty() ); // the caller pushed this file's frame
    FShaderPreprocessOutput &Output = InOutExpansion.Output;
    const USize FrameIndex          = InOutExpansion.Stack.size() - 1U;

    FShaderLineScanner Scanner( InSource );
    while ( not Scanner.AtEnd() )
    {
        const FShaderLine Line                = Scanner.ReadLine();
        InOutExpansion.Stack[FrameIndex].Line = Line.Line;

        if ( Line.Directive )
        {
            const FShaderDirective &Directive = *Line.Directive;

            if ( Directive.Name == "version" )
            {
                if ( InDepth > 0U or InOutExpansion.bRootVersionConsumed )
                {
                    Output.Diagnostics.push_back(
                        MakeShaderDiagnostic( EShaderDiagnosticSeverity::Warning, EShaderIssueCode::PreprocessorError,
                                              "Ignored #version directive: only the first one of the root source is kept.",
                                              InOutExpansion.Stack[FrameIndex].Path, Line.Line ) );
                }
                else
                {
                    InOutExpansion.bRootVersionConsumed = true;
                }
                InOutExpansion.Emitter.EmitBlankLine(); // keeps line numbering aligned
                continue;
            }

            if ( Directive.Name == "include" )
            {
                if ( const TOptional<FStringView> IncludeName = ParseShaderInclude( Directive ) )
                {
                    LUMEN_TRY_EXPECT_ERROR( ExpandInclude( InOutExpansion, *IncludeName, InSourceId, Line.Line, InDepth ) );
                    continue;
                }
            }

            if ( IsShaderPragmaOnce( Directive ) )
            {
                Output.Diagnostics.push_back(
                    MakeShaderDiagnostic( EShaderDiagnosticSeverity::Warning, EShaderIssueCode::PreprocessorError,
                                          "#pragma once is not honored by the GLSL driver; use #ifndef include guards.",
                                          InOutExpansion.Stack[FrameIndex].Path, Line.Line ) );
            }
        }

        InOutExpansion.Emitter.EmitLine( Line.Text );
    }
    return {};
}

Lumen::FShaderCompileStatus Lumen::FShaderPreprocessor::ExpandInclude ( FExpansion &InOutExpansion,
                                                                        const FStringView InIncludeName,
                                                                        const UInt32 InParentSourceId,
                                                                        const UInt32 InParentLine,
                                                                        const UInt32 InDepth ) const noexcept
{
    const FShaderCompileInput &Input = InOutExpansion.Input;
    FShaderPreprocessOutput &Output  = InOutExpansion.Output;

    if ( InDepth + 1U > MaxShaderIncludeDepth )
    {
        return MakeUnexpected( MakeLocatedError( InOutExpansion.Stack, EShaderIssueCode::IncludeDepthExceeded,
                                                 "Shader #include nesting exceeds the allowed depth: ", InIncludeName ) );
    }
    if ( InOutExpansion.IncludeCount >= MaxShaderIncludeCount )
    {
        return MakeUnexpected( MakeLocatedError( InOutExpansion.Stack, EShaderIssueCode::IncludeDepthExceeded,
                                                 "Shader expands too many #include directives: ", InIncludeName ) );
    }
    ++InOutExpansion.IncludeCount;

    FShaderLoadResult Loaded = LoadShaderSource( Input.Environment, InOutExpansion.FileSystem, InIncludeName,
                                                 InOutExpansion.Stack.back().Path, Input.IncludeDirectories );
    if ( not Loaded ) [[unlikely]]
    {
        FShaderCompileError Error = std::move( Loaded ).Error();
        if ( Error.Code == EShaderIssueCode::SourceNotFound )
        {
            Error = MakeShaderError( EShaderIssueCode::IncludeNotFound, "Shader #include was not found: ", InIncludeName );
        }
        AttachLocation( InOutExpansion.Stack, Error );
        return MakeUnexpected( std::move( Error ) );
    }

    const FShaderSourceFile &File = Loaded->File;
    if ( Algo::AnyOf( InOutExpansion.Stack, [&File] ( const FIncludeFrame &InFrame ) noexcept -> Bool
    {
        return InFrame.Path == File.ResolvedPath;
    } ) )
    {
        return MakeUnexpected( MakeLocatedError( InOutExpansion.Stack, EShaderIssueCode::IncludeCycle,
                                                 "Cyclic shader include: ", File.ResolvedPath ) );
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

    const UInt32 SourceId = InOutExpansion.NextSourceId++;
    Output.SourceStringTable.emplace( SourceId, File.ResolvedPath );
    InOutExpansion.Emitter.BeginSource( SourceId );

    InOutExpansion.Stack.push_back( FIncludeFrame{ .Path = File.ResolvedPath, .Line = 0U } );
    LUMEN_TRY_EXPECT_ERROR( Expand( InOutExpansion, Normalized, SourceId, InDepth + 1U ) );
    InOutExpansion.Stack.pop_back();

    /**
     * INFO: Restore the parent. The line after the #include is InParentLine + 1 of the parent string.
     */

    InOutExpansion.Emitter.ResumeSource( InParentSourceId, InParentLine + 1U );
    return {};
}
