/**
 * @file ShaderProgramLoader.cpp
 * @brief Implements the declarative shader program loader.
 */

#include <Algo/Any.hpp>
#include <Filesystem/FilesystemUtils.hpp>

#include <ShaderCompiler/ShaderProgramInput.hpp>
#include <ShaderCompiler/ShaderProgramLoader.hpp>
#include <ShaderCompiler/ShaderProgramLoaderState.hpp>

#include <String/StringUtils.hpp>

#include <Templates/Optional.hpp>

/**
 * Private
 */

namespace
{

/** @brief Returns the explicit source file, or the `<Name><Extension>` convention file. */
[[nodiscard]] Lumen::FString ProgramFileName ( const Lumen::FShaderProgramDesc &InProgram,
                                               const Lumen::FString &InExplicitFile,
                                               const Lumen::AnsiChar *InExtension ) noexcept
{
    if ( not InExplicitFile.empty() )
    {
        return InExplicitFile;
    }
    Lumen::FString FileName = InProgram.Name;
    FileName += InExtension;
    return FileName;
}

/* */

/** @brief Resolves one program file against the search roots; an empty root list passes the name through. */
[[nodiscard]] Lumen::TOptional<Lumen::FString> ResolveProgramFile ( const Lumen::FShaderProgramLoaderState &InState,
                                                                    const Lumen::FStringView InFileName ) noexcept
{
    if ( InState.SearchRoots.empty() )
    {
        return Lumen::TOptional<Lumen::FString>( Lumen::FString( InFileName ) );
    }
    const Lumen::TOptional<Lumen::Filesystem::FPath> Resolved = Lumen::Filesystem::ResolveExistingPath(
        InState.CompilerConfig.GetFileSystem(), InFileName, Lumen::FStringView{}, InState.SearchRoots );
    if ( not Resolved ) [[unlikely]]
    {
        return {};
    }
    return Lumen::TOptional<Lumen::FString>( Resolved->ToString() );
}

/* */

/** @brief Appends the not-yet-present dependencies, keeping every source listed exactly once. */
void AppendDependencies ( Lumen::TVector<Lumen::FString> &InOutDependencies,
                          const Lumen::TVector<Lumen::FString> &InNewDependencies ) noexcept
{
    for ( const Lumen::FString &Dependency : InNewDependencies )
    {
        const Lumen::Bool bAlreadyPresent =
            Lumen::Algo::AnyOf( InOutDependencies, [&Dependency] ( const Lumen::FString &InExisting ) noexcept -> Lumen::Bool
        {
            return InExisting == Dependency;
        } );
        if ( not bAlreadyPresent )
        {
            InOutDependencies.push_back( Dependency );
        }
    }
}

} // namespace

/**
 * Public
 */

Lumen::FShaderProgramLoader::FShaderProgramLoader ( FShaderProgramLoaderConfig InConfig ) noexcept
    : State( MakeUnique<FShaderProgramLoaderState>() )
{
    State->CompilerConfig = InConfig.Compiler;
    State->Compiler       = MakeUnique<FShaderCompiler>( InConfig.Compiler );
    State->Environment    = std::move( InConfig.Environment );
    State->SearchRoots    = std::move( InConfig.SearchRoots );
}

/* */

Lumen::FShaderProgramLoader::~FShaderProgramLoader () noexcept = default;

/* */

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadShaderSet ( const FStringView InProgramName ) noexcept
{
    FShaderProgramDesc Desc;
    Desc.Name = FString( InProgramName );
    return LoadProgram( Desc, false );
}

/* */

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadForwardPassShaderSet ( const FStringView InProgramName ) noexcept
{
    FShaderProgramDesc Desc;
    Desc.Name = FString( InProgramName );
    return LoadProgram( Desc, true );
}

/* */

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadShaderSet ( const FShaderProgramDesc &InProgram ) noexcept
{
    return LoadProgram( InProgram, false );
}

/* */

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadForwardPassShaderSet ( const FShaderProgramDesc &InProgram ) noexcept
{
    return LoadProgram( InProgram, true );
}

/* */

Lumen::TOptional<Lumen::TSharedPtr<const Lumen::FRenderShaderSet>>
Lumen::FShaderProgramLoader::FindShaderSet ( const FStringView InProgramName ) const noexcept
{
    using FIterator          = TMap<FString, FLoadedShaderSet>::const_iterator;
    const FIterator Iterator = State->Programs.find( FString( InProgramName ) );
    if ( Iterator == State->Programs.end() )
    {
        return {};
    }
    return TOptional<TSharedPtr<const FRenderShaderSet>>( Iterator->second.ShaderSet );
}

/* */

Lumen::TOptional<Lumen::TVector<Lumen::FString>>
Lumen::FShaderProgramLoader::FindDependencies ( const FStringView InProgramName ) const noexcept
{
    using FIterator          = TMap<FString, FLoadedShaderSet>::const_iterator;
    const FIterator Iterator = State->Programs.find( FString( InProgramName ) );
    if ( Iterator == State->Programs.end() )
    {
        return {};
    }
    return TOptional<TVector<FString>>( Iterator->second.Dependencies );
}

/* */

Lumen::FShaderCompileStats Lumen::FShaderProgramLoader::GetStats () const noexcept
{
    return State->Compiler->GetAggregateStats();
}

/**
 * Private
 */

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadProgram ( const FShaderProgramDesc &InProgram,
                                                                   const Bool bForwardPass ) noexcept
{
    if ( InProgram.Name.empty() ) [[unlikely]]
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, "A shader program has no name." ) );
    }
    if ( InProgram.EntryPoint.empty() ) [[unlikely]]
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, "A shader program has no entry point." ) );
    }
    if ( State->Programs.contains( InProgram.Name ) ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeShaderError( EShaderIssueCode::InvalidInput, "Duplicate shader program name: ", InProgram.Name ) );
    }

    /**
     * INFO: Resolve and compile both stages first; the registry is only touched on full success,
     *       mirroring FShaderProgramLibrary's pending-state discipline.
     */

    const FString VertexFileName = ProgramFileName( InProgram, InProgram.VertexSourceFile, ".vert" );
    const FString PixelFileName  = ProgramFileName( InProgram, InProgram.PixelSourceFile, ".frag" );

    LUMEN_OPTIONAL_AS( ResolvedVertex, ResolveProgramFile( *State, VertexFileName ),
                       MakeShaderError( EShaderIssueCode::SourceNotFound, "Shader source was not found: ", VertexFileName ) );
    LUMEN_OPTIONAL_AS( ResolvedPixel, ResolveProgramFile( *State, PixelFileName ),
                       MakeShaderError( EShaderIssueCode::SourceNotFound, "Shader source was not found: ", PixelFileName ) );

    LUMEN_EXPECT( Vertex, State->Compiler->Compile( MakeShaderCompileInput( InProgram, ResolvedVertex, ERenderShaderStage::Vertex,
                                                                            State->Environment, State->SearchRoots ) ) );
    LUMEN_EXPECT( Pixel, State->Compiler->Compile( MakeShaderCompileInput( InProgram, ResolvedPixel, ERenderShaderStage::Pixel,
                                                                           State->Environment, State->SearchRoots ) ) );

    if ( Vertex->Format != Pixel->Format ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeShaderError( EShaderIssueCode::UnsupportedFormat, "Vertex and pixel shaders compiled to different formats." ) );
    }

    const UInt32 VertexConstantBytes = Vertex->ResourceTable.InlineConstantBytes;
    const UInt32 PixelConstantBytes  = Pixel->ResourceTable.InlineConstantBytes;
    if ( VertexConstantBytes > 0U and PixelConstantBytes > 0U and VertexConstantBytes != PixelConstantBytes ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeShaderError( EShaderIssueCode::InvalidInput, "Vertex and pixel inline constant blocks differ." ) );
    }
    const UInt32 ConstantBytes = VertexConstantBytes > PixelConstantBytes ? VertexConstantBytes : PixelConstantBytes;

    if ( bForwardPass and ConstantBytes < FRenderShaderSet::ForwardPassInlineConstantBytes ) [[unlikely]]
    {
        FString Message = "Shader program '";
        Message += InProgram.Name;
        Message += "' must provide at least ";
        Message += ToString( static_cast<UInt64>( FRenderShaderSet::ForwardPassInlineConstantBytes ) );
        Message += " inline-constant bytes (UniformBlock0: view, projection, world); reflected ";
        Message += ToString( static_cast<UInt64>( ConstantBytes ) );
        Message += ".";
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, Message ) );
    }

    FRenderShaderSet ShaderSet;
    ShaderSet.VertexBytecode      = Vertex->Code;
    ShaderSet.PixelBytecode       = Pixel->Code;
    ShaderSet.VertexEntryPoint    = InProgram.EntryPoint;
    ShaderSet.PixelEntryPoint     = InProgram.EntryPoint;
    ShaderSet.Format              = Vertex->Format;
    ShaderSet.InlineConstantBytes = ConstantBytes;

    TVector<FString> Dependencies;
    AppendDependencies( Dependencies, Vertex->Dependencies );
    AppendDependencies( Dependencies, Pixel->Dependencies );

    const TSharedRef<const FRenderShaderSet> SharedSet = MakeShared<const FRenderShaderSet>( std::move( ShaderSet ) );
    State->Programs.insert_or_assign( InProgram.Name,
                                      FLoadedShaderSet{ .ShaderSet = SharedSet, .Dependencies = std::move( Dependencies ) } );
    return FShaderSetResult( TSharedPtr<const FRenderShaderSet>( SharedSet ) );
}
