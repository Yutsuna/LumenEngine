/**
 * @file ShaderLibrary.cpp
 * @brief Implements the named shader program library.
 */

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>

#include <ShaderCompiler/ShaderProgramAssembler.hpp>
#include <ShaderCompiler/ShaderProgramState.hpp>

/**
 * Private
 */

namespace
{

/** @brief Builds one compile input from a declarative program description. */
Lumen::FShaderCompileInput MakeInput ( const Lumen::FShaderProgramDesc &InProgram,
                                       const Lumen::FStringView InSourceFile,
                                       const Lumen::ERenderShaderStage InStage ) noexcept
{
    Lumen::FShaderCompileInput Input;
    Input.VirtualSourceFile  = Lumen::FString( InSourceFile );
    Input.Stage              = InStage;
    Input.EntryPoint         = InProgram.EntryPoint;
    Input.Flags              = Lumen::EShaderCompileFlags::LineDirectives;
    Input.IncludeDirectories = InProgram.IncludeDirectories;
    Lumen::Algo::ForEach( InProgram.Defines, [&Input] ( const auto &InDefinition ) noexcept
    {
        Input.Environment.Definitions.insert_or_assign( InDefinition.first, InDefinition.second );
    } );
    return Input;
}

} // namespace

/**
 * Public
 */

Lumen::FShaderProgramLibrary::FShaderProgramLibrary () noexcept : State( MakeUnique<FShaderProgramLibraryState>() )
{
    /* */
}

Lumen::FShaderProgramLibrary::~FShaderProgramLibrary () noexcept = default;

const Lumen::FProgramEntry *Lumen::FShaderProgramLibrary::FindProgram ( const FStringView InProgramName ) const noexcept
{
    const auto Iterator = State->Programs.find( FString( InProgramName ) );
    return Iterator == State->Programs.end() ? nullptr : &Iterator->second;
}

Lumen::FRenderExtensionExpected
Lumen::FShaderProgramLibrary::Initialize ( IRenderFeatureHost &InHost, const TVector<FShaderProgramDesc> &InPrograms ) noexcept
{
    TVector<FString> Roots;
    Algo::ForEach( InPrograms, [&Roots] ( const FShaderProgramDesc &InProgram ) noexcept
    {
        Algo::ForEach( InProgram.IncludeDirectories, [&Roots] ( const FString &InDirectory ) noexcept
        {
            if ( not Algo::AnyOf( Roots, [&InDirectory] ( const FString &InRoot ) noexcept -> Bool
            {
                return InRoot == InDirectory;
            } ) )
            {
                Roots.push_back( InDirectory );
            }
        } );
    } );

    /** INFO: Build into a state so a failure cannot leave a half-initialized library behind. */
    FShaderProgramLibraryState Pending;
    FShaderCompilerConfig CompilerConfig;
    CompilerConfig.Backend = MakeShaderSourceBackend();
    CompilerConfig.Cache   = MakeShaderMemoryCache();
    Pending.Compiler       = MakeUnique<FShaderCompiler>( std::move( CompilerConfig ) );

    for ( const FShaderProgramDesc &Program : InPrograms )
    {
        if ( Program.Name.empty() )
        {
            return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                          .Message = "A shader program has no name." } );
        }
        if ( Pending.Programs.contains( Program.Name ) )
        {
            FString Message{ "Duplicate shader program name: " };
            Message.append( Program.Name.data(), Program.Name.size() );
            return MakeUnexpected( FRenderExtensionError{ .Code = ERenderExtensionErrorCode::InvalidDesc, .Message = Message } );
        }

        LUMEN_EXPECT( Vertex,
                      Pending.Compiler->Compile( MakeInput( Program, Program.VertexSourceFile, ERenderShaderStage::Vertex ) ) );
        LUMEN_EXPECT( Pixel,
                      Pending.Compiler->Compile( MakeInput( Program, Program.PixelSourceFile, ERenderShaderStage::Pixel ) ) );

        FAssembledProgram Assembled;
        LUMEN_TRY_EXPECT_ERROR( FShaderProgramAssembler::Assemble( Program, *Vertex, *Pixel, InHost, Assembled ) );

        FProgramEntry Entry;
        Entry.Pipeline       = Assembled.Pipeline;
        Entry.VertexShader   = Assembled.VertexShader;
        Entry.PixelShader    = Assembled.PixelShader;
        Entry.BindingLayout  = Assembled.BindingLayout;
        Entry.CompiledVertex = Vertex;
        Entry.CompiledPixel  = Pixel;
        Pending.Programs.insert_or_assign( Program.Name, std::move( Entry ) );
        Pending.Layouts.insert_or_assign( Assembled.LayoutKey, Assembled.BindingLayout );
    }

    *State = std::move( Pending );
    return {};
}

Lumen::TOptional<Lumen::FRenderPipelineRef>
Lumen::FShaderProgramLibrary::FindPipeline ( const FStringView InProgramName ) const noexcept
{
    const FProgramEntry *Entry = FindProgram( InProgramName );
    if ( Entry == nullptr )
    {
        return {};
    }
    return TOptional<FRenderPipelineRef>( Entry->Pipeline );
}

Lumen::TOptional<Lumen::FRenderShaderRef>
Lumen::FShaderProgramLibrary::FindShader ( const FStringView InProgramName, const ERenderShaderStage InStage ) const noexcept
{
    if ( InStage != ERenderShaderStage::Vertex and InStage != ERenderShaderStage::Pixel )
    {
        return {};
    }
    const FProgramEntry *Entry = FindProgram( InProgramName );
    if ( Entry == nullptr )
    {
        return {};
    }
    return TOptional<FRenderShaderRef>( InStage == ERenderShaderStage::Vertex ? Entry->VertexShader : Entry->PixelShader );
}

Lumen::TOptional<Lumen::FShaderCompileOutputRef>
Lumen::FShaderProgramLibrary::FindCompiledShader ( const FStringView InProgramName,
                                                   const ERenderShaderStage InStage ) const noexcept
{
    if ( InStage != ERenderShaderStage::Vertex and InStage != ERenderShaderStage::Pixel )
    {
        return {};
    }
    const FProgramEntry *Entry = FindProgram( InProgramName );
    if ( Entry == nullptr )
    {
        return {};
    }
    return TOptional<FShaderCompileOutputRef>( InStage == ERenderShaderStage::Vertex ? Entry->CompiledVertex
                                                                                     : Entry->CompiledPixel );
}

Lumen::TOptional<Lumen::FRenderBindingLayoutRef>
Lumen::FShaderProgramLibrary::FindBindingLayout ( const FStringView InProgramName ) const noexcept
{
    const FProgramEntry *Entry = FindProgram( InProgramName );
    if ( Entry == nullptr )
    {
        return {};
    }
    return TOptional<FRenderBindingLayoutRef>( Entry->BindingLayout );
}
