/**
 * @file ShaderLibrary.cpp
 * @brief Implements the named shader program library.
 */

#include <Templates/Optional.hpp>

#include <ShaderCompiler/ShaderProgramAssembler.hpp>
#include <ShaderCompiler/ShaderProgramState.hpp>
#include <format>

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
    Input.VirtualSourceFile       = Lumen::FString( InSourceFile );
    Input.Stage                   = InStage;
    Input.EntryPoint              = InProgram.EntryPoint;
    Input.Flags                   = Lumen::EShaderCompileFlags::LineDirectives;
    Input.IncludeDirectories      = InProgram.IncludeDirectories;
    Input.Environment.Definitions = InProgram.Defines;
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

/* */

Lumen::FShaderProgramLibrary::~FShaderProgramLibrary () noexcept = default;

/* */

Lumen::FRenderExtensionExpected Lumen::FShaderProgramLibrary::Initialize ( IRenderFeatureHost &InHost,
                                                                           const TVector<FShaderProgramDesc> &InPrograms,
                                                                           const FShaderCompilerConfig &InConfig ) noexcept
{
    /**
     * INFO: Build into a state so a failure cannot leave a half-initialized library behind.
     */
    FShaderProgramLibraryState Pending;
    Pending.Compiler = MakeUnique<FShaderCompiler>( InConfig );

    for ( const FShaderProgramDesc &Program : InPrograms )
    {

        if ( Program.Name.empty() )
        {
            return MakeRenderInvalidDesc( "A shader program has no name." );
        }

        /**
         * INFO: If the program name is already in the map, it is a duplicate.
         */

        if ( Pending.Programs.contains( Program.Name ) )
        {
            return MakeRenderInvalidDesc( std::format( "Duplicate shader program name: {}", Program.Name ) );
        }

        /**
         * INFO: Compile the vertex and pixel shaders for the program.
         */

        LUMEN_EXPECT( Vertex,
                      Pending.Compiler->Compile( MakeInput( Program, Program.VertexSourceFile, ERenderShaderStage::Vertex ) ) );
        LUMEN_EXPECT( Pixel,
                      Pending.Compiler->Compile( MakeInput( Program, Program.PixelSourceFile, ERenderShaderStage::Pixel ) ) );

        /**
         * INFO: Assemble the program from the compiled shaders.
         */

        FAssembledProgram Assembled;
        LUMEN_TRY_EXPECT_ERROR( FShaderProgramAssembler::Assemble( Program, *Vertex, *Pixel, InHost, Assembled ) );

        /**
         * INFO: Store the assembled program in the pending state.
         */

        FProgramEntry Entry;
        Entry.Pipeline       = Assembled.Pipeline;
        Entry.VertexShader   = Assembled.VertexShader;
        Entry.PixelShader    = Assembled.PixelShader;
        Entry.BindingLayout  = Assembled.BindingLayout;
        Entry.BindingSet     = Assembled.BindingSet;
        Entry.CompiledVertex = Vertex;
        Entry.CompiledPixel  = Pixel;
        Pending.Programs.insert_or_assign( Program.Name, std::move( Entry ) );
    }

    *State = std::move( Pending );
    return {};
}

/* */

Lumen::TOptional<Lumen::FRenderPipelineRef>
Lumen::FShaderProgramLibrary::FindPipeline ( const FStringView InProgramName ) const noexcept
{
    return FindProgram( InProgramName )
        .Transform( [] ( const FProgramEntry *InEntry ) noexcept
    {
        return InEntry->Pipeline;
    } );
}

/* */

Lumen::TOptional<Lumen::FRenderShaderRef>
Lumen::FShaderProgramLibrary::FindShader ( const FStringView InProgramName, const ERenderShaderStage InStage ) const noexcept
{
    if ( InStage != ERenderShaderStage::Vertex and InStage != ERenderShaderStage::Pixel )
    {
        return {};
    }

    return FindProgram( InProgramName )
        .Transform( [InStage] ( const FProgramEntry *InEntry ) noexcept
    {
        return InStage == ERenderShaderStage::Vertex ? InEntry->VertexShader : InEntry->PixelShader;
    } );
}

/* */

Lumen::TOptional<Lumen::FShaderCompileOutputRef>
Lumen::FShaderProgramLibrary::FindCompiledShader ( const FStringView InProgramName,
                                                   const ERenderShaderStage InStage ) const noexcept
{
    if ( InStage != ERenderShaderStage::Vertex and InStage != ERenderShaderStage::Pixel )
    {
        return {};
    }
    return FindProgram( InProgramName )
        .Transform( [InStage] ( const FProgramEntry *InEntry ) noexcept
    {
        return InStage == ERenderShaderStage::Vertex ? InEntry->CompiledVertex : InEntry->CompiledPixel;
    } );
}

/* */

Lumen::TOptional<Lumen::FRenderBindingLayoutRef>
Lumen::FShaderProgramLibrary::FindBindingLayout ( const FStringView InProgramName ) const noexcept
{
    return FindProgram( InProgramName )
        .AndThen( [] ( const FProgramEntry *InEntry ) noexcept -> TOptional<FRenderBindingLayoutRef>
    {
        if ( not InEntry->BindingLayout ) [[unlikely]]
        {
            return {};
        }
        return TOptional<FRenderBindingLayoutRef>( InEntry->BindingLayout );
    } );
}

/* */

Lumen::TOptional<Lumen::FRenderBindingSetRef>
Lumen::FShaderProgramLibrary::FindBindingSet ( const FStringView InProgramName ) const noexcept
{
    return FindProgram( InProgramName )
        .AndThen( [] ( const FProgramEntry *InEntry ) noexcept -> TOptional<FRenderBindingSetRef>
    {
        if ( not InEntry->BindingSet ) [[unlikely]]
        {
            return {};
        }
        return TOptional<FRenderBindingSetRef>( InEntry->BindingSet );
    } );
}

/**
 * Private
 */

Lumen::TOptional<const Lumen::FProgramEntry *>
Lumen::FShaderProgramLibrary::FindProgram ( const FStringView InProgramName ) const noexcept
{
    using FIterator          = TMap<FString, FProgramEntry>::const_iterator;
    const FIterator Iterator = State->Programs.find( FString( InProgramName ) );

    if ( Iterator == State->Programs.end() )
    {
        return {};
    }
    return TOptional<const FProgramEntry *>( &Iterator->second );
}
