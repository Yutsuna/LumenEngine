/**
 * @file ShaderPreprocessor.cpp
 * @brief Implements include expansion, define prelude injection and #line mapping.
 */

#include <Core/CoreDefinitions.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>
#include <Algo/Sort.hpp>
#include <Filesystem/File.hpp>
#include <Filesystem/FilesystemUtils.hpp>
#include <String/StringUtils.hpp>
#include <Templates/Pair.hpp>

#include <ShaderCompiler/ShaderPreprocessor.hpp>

namespace
{

constexpr Lumen::UInt32 MaxShaderIncludeDepth = 16U;
constexpr Lumen::UInt32 MaxShaderIncludeCount = 1024U;
constexpr Lumen::UInt32 PreludeSourceId       = 0U;

/** @brief One file currently being expanded; Line is the line being processed in that file. */
struct FIncludeFrame final
{
    Lumen::FString Path;
    Lumen::UInt32 Line = 0U;
};

/** @brief Normalizes all newline conventions to '\n'. */
Lumen::FString NormalizeLines ( const Lumen::FStringView InSource ) noexcept
{
    Lumen::FString Result;
    Result.reserve( InSource.size() );
    Lumen::USize Offset = 0U;
    while ( Offset < InSource.size() )
    {
        if ( InSource[Offset] == '\r' )
        {
            if ( Offset + 1U < InSource.size() and InSource[Offset + 1U] == '\n' )
            {
                ++Offset;
            }
            Result.push_back( '\n' );
            ++Offset;
            continue;
        }
        Result.push_back( InSource[Offset] );
        ++Offset;
    }
    return Result;
}

/** @brief Tracks multi-line comments so commented-out directives are ignored. */
void UpdateBlockCommentState ( const Lumen::FStringView InLine, Lumen::Bool &InOutInBlockComment ) noexcept
{
    Lumen::USize Offset = 0U;
    while ( Offset < InLine.size() )
    {
        if ( not InOutInBlockComment )
        {
            const Lumen::USize Open        = InLine.find( "/*", Offset );
            const Lumen::USize LineComment = InLine.find( "//", Offset );
            if ( LineComment != Lumen::FStringView::npos and ( Open == Lumen::FStringView::npos or LineComment < Open ) )
            {
                return;
            }
            if ( Open == Lumen::FStringView::npos )
            {
                return;
            }
            InOutInBlockComment = true;
            Offset              = Open + 2U;
            continue;
        }
        const Lumen::USize Close = InLine.find( "*/", Offset );
        if ( Close == Lumen::FStringView::npos )
        {
            return;
        }
        InOutInBlockComment = false;
        Offset              = Close + 2U;
    }
}

/** @brief True when the remaining text of a directive only holds whitespace and comments. */
Lumen::Bool IsTrailingTrivia ( Lumen::FStringView InText ) noexcept
{
    while ( true )
    {
        InText = Lumen::StripParam( InText );
        if ( InText.empty() or InText.starts_with( "//" ) )
        {
            return true;
        }
        if ( not InText.starts_with( "/*" ) )
        {
            return false;
        }
        const Lumen::USize Close = InText.find( "*/", 2U );
        if ( Close == Lumen::FStringView::npos )
        {
            return false;
        }
        InText.remove_prefix( Close + 2U );
    }
}

/** @brief Returns the quoted/bracketed filename of an #include directive; trailing comments are allowed. */
Lumen::TOptional<Lumen::FString> ParseInclude ( const Lumen::FStringView InLine ) noexcept
{
    Lumen::FStringView Line = Lumen::StripParam( InLine );
    if ( Line.empty() or Line.front() != '#' )
    {
        return {};
    }
    Line.remove_prefix( 1U );
    Line = Lumen::StripParam( Line );
    constexpr Lumen::FStringView Keyword{ "include" };
    if ( not Line.starts_with( Keyword ) )
    {
        return {};
    }
    Line.remove_prefix( Keyword.size() );
    Line = Lumen::StripParam( Line );
    if ( Line.empty() or ( Line.front() != '"' and Line.front() != '<' ) )
    {
        return {};
    }
    const Lumen::AnsiChar Closing = Line.front() == '"' ? '"' : '>';
    Line.remove_prefix( 1U );
    const Lumen::USize End = Line.find( Closing );
    if ( End == Lumen::FStringView::npos or not IsTrailingTrivia( Line.substr( End + 1U ) ) )
    {
        return {};
    }
    return Lumen::TOptional<Lumen::FString>( Lumen::FString( Line.substr( 0U, End ) ) );
}

/** @brief Recognizes a genuine #version directive, ignoring longer identifiers such as #versioned. */
Lumen::Bool IsVersionDirective ( const Lumen::FStringView InLine ) noexcept
{
    constexpr Lumen::FStringView Keyword{ "#version" };
    const Lumen::FStringView Directive = Lumen::StripParam( InLine );
    return Directive.starts_with( Keyword ) and
           ( Directive.size() == Keyword.size() or Lumen::IsSpace( Directive[Keyword.size()] ) );
}

/** @brief Recognizes "#pragma once", which the GLSL driver ignores. */
Lumen::Bool IsPragmaOnce ( const Lumen::FStringView InLine ) noexcept
{
    Lumen::FStringView Text = Lumen::StripParam( InLine );
    if ( Text.empty() or Text.front() != '#' )
    {
        return false;
    }
    Text.remove_prefix( 1U );
    Text = Lumen::StripParam( Text );
    constexpr Lumen::FStringView Keyword{ "pragma" };
    if ( not Text.starts_with( Keyword ) )
    {
        return false;
    }
    Text.remove_prefix( Keyword.size() );
    Text = Lumen::StripParam( Text );
    constexpr Lumen::FStringView Once{ "once" };
    return Text.starts_with( Once ) and IsTrailingTrivia( Text.substr( Once.size() ) );
}

/** @brief Returns the first #version line of the root (outside block comments), newline included. */
Lumen::FString ExtractVersion ( const Lumen::FStringView InSource ) noexcept
{
    Lumen::Bool bInBlockComment = false;
    Lumen::USize Offset         = 0U;
    while ( Offset < InSource.size() )
    {
        const Lumen::USize Newline = InSource.find( '\n', Offset );
        const Lumen::USize End     = ( Newline == Lumen::FStringView::npos ) ? InSource.size() : Newline;
        const Lumen::FStringView Line( InSource.data() + Offset, End - Offset );
        if ( not bInBlockComment and IsVersionDirective( Line ) )
        {
            return Lumen::FString( Line ) + "\n";
        }
        UpdateBlockCommentState( Line, bInBlockComment );
        Offset = ( Newline == Lumen::FStringView::npos ) ? InSource.size() : Newline + 1U;
    }
    return {};
}

/** @brief Builds a deterministic #define prelude placed after #version. */
Lumen::FString BuildDefinePrelude ( const Lumen::FShaderCompilerEnvironment &InEnvironment ) noexcept
{
    Lumen::TVector<Lumen::TPair<Lumen::FString, Lumen::FString>> Definitions;
    Definitions.reserve( InEnvironment.Definitions.size() );
    Lumen::Algo::ForEach( InEnvironment.Definitions, [&Definitions] ( const auto &InDefinition ) noexcept
    {
        Definitions.emplace_back( InDefinition.first, InDefinition.second );
    } );
    Lumen::Algo::Sort( Definitions,
                       [] ( const Lumen::TPair<Lumen::FString, Lumen::FString> &InLeft,
                            const Lumen::TPair<Lumen::FString, Lumen::FString> &InRight ) noexcept -> Lumen::Bool
    {
        return InLeft.first < InRight.first;
    } );

    Lumen::FString Prelude;
    Lumen::Algo::ForEach( Definitions, [&Prelude] ( const auto &InDefinition ) noexcept
    {
        Prelude += "#define " + InDefinition.first + " " + InDefinition.second + "\n";
    } );
    return Prelude;
}

/** @brief Appends "#line <Line> <SourceId>": the next output line is line InLine of source string InSourceId. */
void AppendLineDirective ( Lumen::FString &InOutText, const Lumen::UInt32 InLine, const Lumen::UInt32 InSourceId ) noexcept
{
    InOutText += "#line ";
    InOutText += Lumen::ToString( static_cast<Lumen::UInt64>( InLine ) );
    InOutText += ' ';
    InOutText += Lumen::ToString( static_cast<Lumen::UInt64>( InSourceId ) );
    InOutText += '\n';
}

Lumen::FShaderDiagnostic MakeDiagnostic ( const Lumen::EShaderDiagnosticSeverity InSeverity,
                                          const Lumen::EShaderIssueCode InCode,
                                          const Lumen::FStringView InMessage,
                                          const Lumen::FStringView InFile,
                                          const Lumen::UInt32 InLine ) noexcept
{
    Lumen::FShaderDiagnostic Diagnostic;
    Diagnostic.Severity   = InSeverity;
    Diagnostic.Code       = InCode;
    Diagnostic.Message    = Lumen::FString( InMessage );
    Diagnostic.SourceFile = Lumen::FString( InFile );
    Diagnostic.Line       = InLine;
    return Diagnostic;
}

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
    Located.push_back(
        MakeDiagnostic( Lumen::EShaderDiagnosticSeverity::Error, InOutError.Code, InOutError.Message, Top.Path, Top.Line ) );
    for ( Lumen::USize Remaining = InStack.size() - 1U; Remaining > 0U; --Remaining )
    {
        const FIncludeFrame &Frame = InStack[Remaining - 1U];
        Located.push_back( MakeDiagnostic( Lumen::EShaderDiagnosticSeverity::Info, Lumen::EShaderIssueCode::None,
                                           "Included from here.", Frame.Path, Frame.Line ) );
    }
    Lumen::Algo::ForEach( InOutError.Diagnostics, [&Located] ( Lumen::FShaderDiagnostic &InDiagnostic ) noexcept
    {
        Located.push_back( std::move( InDiagnostic ) );
    } );
    InOutError.Diagnostics = std::move( Located );
}

Lumen::FShaderCompileError MakeLocatedError ( const Lumen::TVector<FIncludeFrame> &InStack,
                                              const Lumen::EShaderIssueCode InCode,
                                              const Lumen::FStringView InMessage,
                                              const Lumen::FStringView InSubject ) noexcept
{
    Lumen::FString Message( InMessage );
    Message.append( InSubject.data(), InSubject.size() );
    Lumen::FShaderCompileError Error = Lumen::MakeShaderError( InCode, Message );
    AttachLocation( InStack, Error );
    return Error;
}

/** @brief Builds a SourceNotFound shader error from a Core filesystem miss. */
Lumen::FShaderCompileError MakeFileNotFound ( const Lumen::FStringView InPrefix, const Lumen::FStringView InName ) noexcept
{
    Lumen::FString Message( InPrefix );
    Message.append( InName.data(), InName.size() );
    return Lumen::MakeShaderError( Lumen::EShaderIssueCode::SourceNotFound, Message );
}

/** @brief Loads one file through Core's filesystem and reports the resolved path with its text. */
Lumen::FShaderFileResult LoadShaderFile ( Lumen::Filesystem::IFileSystem &InFileSystem,
                                          const Lumen::FStringView InName,
                                          const Lumen::FStringView InParent,
                                          const Lumen::TSpan<const Lumen::FString> InRoots ) noexcept
{
    const Lumen::TOptional<Lumen::Filesystem::FPath> Resolved =
        Lumen::Filesystem::ResolveExistingPath( InFileSystem, InName, InParent, InRoots );
    if ( not Resolved ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( MakeFileNotFound( "Shader source was not found: ", InName ) );
    }
    auto Text = Lumen::Filesystem::FFile::ReadAllText( InFileSystem, *Resolved );
    if ( not Text ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( MakeFileNotFound( "Unable to read shader source: ", Resolved->ToString() ) );
    }
    return Lumen::FShaderSourceFile{ Resolved->ToString(), std::move( *Text ) };
}

} // namespace

/** @brief Mutable state of one preprocessing run; keeps the preprocessor itself stateless and reentrant. */
struct Lumen::FShaderPreprocessor::FExpansion final
{
    const FShaderCompileInput &Input;
    Filesystem::IFileSystem &FileSystem;
    FShaderPreprocessOutput &Output;
    TVector<FIncludeFrame> Stack;
    UInt32 NextSourceId       = 1U;
    UInt32 IncludeCount       = 0U;
    Bool bRootVersionConsumed = false;
};

Lumen::FShaderPreprocessResult Lumen::FShaderPreprocessor::Run ( const FShaderCompileInput &InInput,
                                                                 Filesystem::IFileSystem &InFileSystem ) const noexcept
{
    FShaderPreprocessOutput Output;
    FExpansion Expansion{ InInput, InFileSystem, Output, {}, 1U, 0U, false };

    const auto Overlay  = InInput.Environment.VirtualIncludes.find( InInput.VirtualSourceFile );
    const Bool bOverlay = Overlay != InInput.Environment.VirtualIncludes.end();
    LUMEN_EXPECT(
        Root, bOverlay ? FShaderFileResult( FShaderSourceFile{ InInput.VirtualSourceFile, Overlay->second } )
                       : LoadShaderFile( InFileSystem, InInput.VirtualSourceFile, FStringView(), InInput.IncludeDirectories ) );

    const FShaderSourceFile &RootFile = Root;
    const FString Normalized          = NormalizeLines( RootFile.Text );
    const UInt32 RootId               = Expansion.NextSourceId++;

    Output.IncludeMap.insert_or_assign( RootFile.ResolvedPath, Normalized );
    Output.SourceStringTable.emplace( PreludeSourceId, FString( "<prelude>" ) );
    Output.SourceStringTable.emplace( RootId, RootFile.ResolvedPath );
    if ( not bOverlay )
    {
        Output.Dependencies.push_back( RootFile.ResolvedPath );
    }

    const FString Version = ExtractVersion( Normalized );
    if ( Version.empty() )
    {
        const Bool bStrict              = HasAnyFlags( InInput.Flags, EShaderCompileFlags::StrictMode );
        const FShaderDiagnostic Missing = MakeDiagnostic(
            bStrict ? EShaderDiagnosticSeverity::Error : EShaderDiagnosticSeverity::Warning, EShaderIssueCode::PreprocessorError,
            "Shader root has no #version directive; the driver assumes GLSL 1.10.", RootFile.ResolvedPath, 1U );
        if ( bStrict )
        {
            FShaderCompileError Error = MakeShaderError( EShaderIssueCode::PreprocessorError, Missing.Message );
            Error.Diagnostics.push_back( Missing );
            return MakeUnexpected( std::move( Error ) );
        }
        Output.Diagnostics.push_back( Missing );
    }

    // Prelude (version + defines) is source string 0; the root starts at line 1 of its own string.
    Output.Source = Version;
    Output.Source += BuildDefinePrelude( InInput.Environment );
    if ( HasAnyFlags( InInput.Flags, EShaderCompileFlags::LineDirectives ) )
    {
        AppendLineDirective( Output.Source, 1U, RootId );
    }

    Expansion.Stack.push_back( FIncludeFrame{ RootFile.ResolvedPath, 0U } );
    LUMEN_TRY_EXPECT_ERROR( Expand( Expansion, Normalized, RootId, 0U ) );
    return Output;
}

Lumen::FShaderCompileStatus Lumen::FShaderPreprocessor::Expand ( FExpansion &InOutExpansion,
                                                                 const FStringView InSource,
                                                                 const UInt32 InSourceId,
                                                                 const UInt32 InDepth ) const noexcept
{
    FShaderPreprocessOutput &Output = InOutExpansion.Output;
    const USize FrameIndex          = InOutExpansion.Stack.size() - 1U; // the caller pushed this file's frame
    LUMEN_ASSERT( FrameIndex < InOutExpansion.Stack.size() );

    Bool bInBlockComment = false;
    UInt32 LineNumber    = 0U;
    USize Offset         = 0U;
    while ( Offset < InSource.size() )
    {
        ++LineNumber;
        InOutExpansion.Stack[FrameIndex].Line = LineNumber;

        const USize Newline = InSource.find( '\n', Offset );
        const USize End     = ( Newline == FStringView::npos ) ? InSource.size() : Newline;
        const FStringView Line( InSource.data() + Offset, End - Offset );
        Offset = ( Newline == FStringView::npos ) ? InSource.size() : Newline + 1U;

        const FStringView Directive = StripParam( Line );
        const Bool bDirective       = not bInBlockComment and not Directive.empty() and Directive.front() == '#';
        UpdateBlockCommentState( Line, bInBlockComment );

        if ( bDirective and IsVersionDirective( Directive ) )
        {
            // The root's first #version was hoisted above the prelude; every other one is dropped.
            if ( InDepth > 0U or InOutExpansion.bRootVersionConsumed )
            {
                Output.Diagnostics.push_back(
                    MakeDiagnostic( EShaderDiagnosticSeverity::Warning, EShaderIssueCode::PreprocessorError,
                                    "Ignored #version directive: only the first one of the root source is kept.",
                                    InOutExpansion.Stack[FrameIndex].Path, LineNumber ) );
            }
            else
            {
                InOutExpansion.bRootVersionConsumed = true;
            }
            Output.Source.push_back( '\n' ); // keeps line numbering aligned
            continue;
        }

        if ( bDirective and IsPragmaOnce( Directive ) )
        {
            Output.Diagnostics.push_back(
                MakeDiagnostic( EShaderDiagnosticSeverity::Warning, EShaderIssueCode::PreprocessorError,
                                "#pragma once is not honored by the GLSL driver; use #ifndef include guards.",
                                InOutExpansion.Stack[FrameIndex].Path, LineNumber ) );
        }
        else
        {
            const TOptional<FString> IncludeName = bDirective ? ParseInclude( Directive ) : TOptional<FString>();
            if ( IncludeName )
            {
                LUMEN_TRY_EXPECT_ERROR( ExpandInclude( InOutExpansion, *IncludeName, InSourceId, LineNumber, InDepth ) );
                continue;
            }
        }

        Output.Source.append( Line.data(), Line.size() );
        Output.Source.push_back( '\n' );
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
    const FString ParentPath         = InOutExpansion.Stack.back().Path;
    const Bool bLineDirectives       = HasAnyFlags( Input.Flags, EShaderCompileFlags::LineDirectives );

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

    const auto Overlay  = Input.Environment.VirtualIncludes.find( FString( InIncludeName ) );
    const Bool bOverlay = Overlay != Input.Environment.VirtualIncludes.end();
    FShaderFileResult Included =
        bOverlay ? FShaderFileResult( FShaderSourceFile{ FString( InIncludeName ), Overlay->second } )
                 : LoadShaderFile( InOutExpansion.FileSystem, InIncludeName, ParentPath, Input.IncludeDirectories );
    if ( not Included ) [[unlikely]]
    {
        FShaderCompileError Error = std::move( Included ).Error();
        if ( Error.Code == EShaderIssueCode::SourceNotFound )
        {
            Error.Code    = EShaderIssueCode::IncludeNotFound;
            Error.Message = FString( "Shader #include was not found: " );
            Error.Message.append( InIncludeName.data(), InIncludeName.size() );
        }
        AttachLocation( InOutExpansion.Stack, Error );
        return MakeUnexpected( std::move( Error ) );
    }

    const FShaderSourceFile &File = *Included;
    if ( Algo::AnyOf( InOutExpansion.Stack, [&File] ( const FIncludeFrame &InFrame ) noexcept -> Bool
    {
        return InFrame.Path == File.ResolvedPath;
    } ) )
    {
        return MakeUnexpected( MakeLocatedError( InOutExpansion.Stack, EShaderIssueCode::IncludeCycle,
                                                 "Cyclic shader include: ", File.ResolvedPath ) );
    }

    // No name-based deduplication: the driver evaluates include guards, so inactive and active
    // occurrences of the same file are both emitted and neutralized correctly.
    const FString Normalized = NormalizeLines( File.Text );
    Output.IncludeMap.insert_or_assign( File.ResolvedPath, Normalized );
    if ( not bOverlay and not Algo::AnyOf( Output.Dependencies, [&File] ( const FString &InDependency ) noexcept -> Bool
    {
        return InDependency == File.ResolvedPath;
    } ) )
    {
        Output.Dependencies.push_back( File.ResolvedPath );
    }

    const UInt32 SourceId = InOutExpansion.NextSourceId++;
    Output.SourceStringTable.emplace( SourceId, File.ResolvedPath );
    if ( bLineDirectives )
    {
        AppendLineDirective( Output.Source, 1U, SourceId );
    }

    InOutExpansion.Stack.push_back( FIncludeFrame{ File.ResolvedPath, 0U } );
    LUMEN_TRY_EXPECT_ERROR( Expand( InOutExpansion, Normalized, SourceId, InDepth + 1U ) );
    InOutExpansion.Stack.pop_back();

    // Restore the parent: the line after the #include is InParentLine + 1 of the parent string.
    if ( bLineDirectives )
    {
        AppendLineDirective( Output.Source, InParentLine + 1U, InParentSourceId );
    }
    return {};
}
