/**
 * @file ShaderCompilerTests.cpp
 * @brief Functional tests for preprocessing, reflection and caching.
 */

#include <Tests/UnitTest.hpp>

#include <Algo/Any.hpp>
#include <CapturingShaderHost.hpp>
#include <Filesystem/MemoryFileSystem.hpp>
#include <Memory/SharedPtr.hpp>
#include <Renderer/Execution/RenderFrameBuilder.hpp>
#include <ShaderCompiler/ShaderCompiler.hpp>
#include <ShaderCompiler/ShaderProgramLibrary.hpp>
#include <ShaderCompiler/ShaderProgramLoader.hpp>

namespace Lumen
{

namespace
{

    FShaderCompilerConfig MakeConfig ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem ) noexcept
    {
        FShaderCompilerConfig Config;
        Config.FileSystem = StaticCastSharedPtr<Filesystem::IFileSystem>( InFileSystem );
        return Config;
    }

    FShaderCompileInput MakeInput ( const FStringView InVirtualFile ) noexcept
    {
        FShaderCompileInput Input;
        Input.VirtualSourceFile = FString( InVirtualFile );
        Input.Stage             = ERenderShaderStage::Pixel;
        Input.EntryPoint        = "main";
        return Input;
    }

    FString SourceText ( const FShaderCompileResult &InResult ) noexcept
    {
        return FString( reinterpret_cast<const AnsiChar *>( ( *InResult )->Code.data() ), ( *InResult )->Code.size() );
    }

    USize CountOccurrences ( const FStringView InText, const FStringView InNeedle ) noexcept
    {
        USize Count  = 0U;
        USize Offset = 0U;
        while ( true )
        {
            const USize Found = InText.find( InNeedle, Offset );
            if ( Found == FStringView::npos )
            {
                return Count;
            }
            ++Count;
            Offset = Found + InNeedle.size();
        }
    }

    FShaderCompileOutput MakeForwardVertexOutput () noexcept
    {
        FShaderCompileOutput Output;
        Output.EntryPoint                        = "main";
        Output.bHasEntryPoint                    = true;
        Output.ResourceTable.InlineConstantBytes = 192U;
        Output.ResourceTable.InlineBlockName     = "LumenForward";
        Output.ResourceTable.InlineBlockInstance = "Frame";
        Output.ResourceTable.InlineBlockBinding.Emplace( 0U );
        Output.ParameterMap.Add( "View", FShaderParameterAllocation{
                                             .Name = "View", .BufferIndex = 0U, .Offset = 0U, .Size = 64U, .TypeName = "mat4" } );
        Output.ParameterMap.Add( "Projection",
                                 FShaderParameterAllocation{
                                     .Name = "Projection", .BufferIndex = 0U, .Offset = 64U, .Size = 64U, .TypeName = "mat4" } );
        Output.ParameterMap.Add(
            "World",
            FShaderParameterAllocation{ .Name = "World", .BufferIndex = 0U, .Offset = 128U, .Size = 64U, .TypeName = "mat4" } );
        Output.Inputs.push_back(
            FShaderStageInterfaceAttribute{ .Location = TOptional<UInt32>( 0U ), .TypeName = "vec3", .Name = "InPosition" } );
        Output.Inputs.push_back(
            FShaderStageInterfaceAttribute{ .Location = TOptional<UInt32>( 1U ), .TypeName = "vec3", .Name = "InColor" } );
        Output.Outputs.push_back(
            FShaderStageInterfaceAttribute{ .Location = TOptional<UInt32>( 0U ), .TypeName = "vec3", .Name = "Color" } );
        return Output;
    }

    FShaderCompileOutput MakeForwardPixelOutput () noexcept
    {
        FShaderCompileOutput Output;
        Output.EntryPoint     = "main";
        Output.bHasEntryPoint = true;
        Output.Inputs.push_back(
            FShaderStageInterfaceAttribute{ .Location = TOptional<UInt32>( 0U ), .TypeName = "vec3", .Name = "Color" } );
        return Output;
    }

    void
    CheckForwardRejected ( const FShaderCompileOutput &InVertex, const FShaderCompileOutput &InPixel, const FStringView InNeedle )
    {
        FShaderCompileStatus Result = ValidateForwardShaderProgram( "ForwardTest", InVertex, InPixel );
        LUMEN_CHECK( not Result );
        if ( Result ) [[unlikely]]
        {
            return;
        }
        const FShaderCompileError Error = std::move( Result ).Error();
        LUMEN_CHECK_EQ( Error.Code, EShaderIssueCode::InvalidInput );
        LUMEN_CHECK( Error.Message.find( InNeedle ) != FString::npos );
    }

} // namespace

LUMEN_TEST( ShaderCompiler, ExpandsIncludesAndInjectsDefines )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Common.glsl", FString( "vec3 Tint() { return vec3( 1.0 ); }\n" ) );
    FileSystem->AddFile( "Main.frag", FString( "#version 460 core\n"
                                               "#include \"Common.glsl\"\n"
                                               "layout( binding = 0 ) uniform sampler2D Source;\n"
                                               "out vec4 OutColor;\n"
                                               "void main() { OutColor = vec4( Tint(), 1.0 ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    FShaderCompileInput Input = MakeInput( "Main.frag" );
    Input.Environment.SetDefine( "LUMINA_TEST", "1" );

    const FShaderCompileResult Result = Compiler.Compile( Input );
    LUMEN_CHECK( Result );
    if ( not Result ) [[unlikely]]
    {
        return;
    }
    const FString Source = SourceText( Result );
    LUMEN_CHECK( Source.find( "#version 460 core" ) != FString::npos );
    LUMEN_CHECK( Source.find( "#define LUMINA_TEST 1" ) != FString::npos );
    LUMEN_CHECK( Source.find( "vec3 Tint()" ) != FString::npos );
    LUMEN_CHECK( Source.find( "#line 1 2" ) != FString::npos );
    LUMEN_CHECK( Source.find( "#line 3 1" ) != FString::npos );
    LUMEN_CHECK_EQ( ( *Result )->Dependencies.size(), 2U );
    LUMEN_CHECK_EQ( ( *Result )->ResourceTable.Bindings.size(), 1U );
    LUMEN_CHECK_EQ( ( *Result )->ResourceTable.Bindings.front().Slot, 0U );
}

LUMEN_TEST( ShaderCompiler, DetectsIncludeCycle )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "A.frag", FString( "#version 460 core\n#include \"B.glsl\"\n" ) );
    FileSystem->AddFile( "B.glsl", FString( "#include \"A.frag\"\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "A.frag" ) );
    LUMEN_CHECK( not Result );
    if ( Result ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( std::move( Result ).Error().Code, EShaderIssueCode::IncludeCycle );
}

LUMEN_TEST( ShaderCompiler, ReflectsStd140UniformBlock )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Constants.frag", FString( "#version 460 core\n"
                                                    "layout( std140, binding = 0 ) uniform LumenForward\n"
                                                    "{\n"
                                                    "    vec4 ResolutionFrame;\n"
                                                    "    vec4 CameraPosition;\n"
                                                    "    vec4 CameraForward;\n"
                                                    "    vec4 CameraRight;\n"
                                                    "    vec4 CameraUp;\n"
                                                    "    vec4 CameraParams;\n"
                                                    "};\n"
                                                    "out vec4 OutColor;\n"
                                                    "void main() { OutColor = CameraParams; }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Constants.frag" ) );
    LUMEN_CHECK( Result );
    if ( not Result ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Result )->ResourceTable.InlineConstantBytes, 96U );
    LUMEN_CHECK_EQ( ( *Result )->ParameterMap.Size(), 6U );
    const TOptional<FShaderParameterAllocation> CameraUp = ( *Result )->ParameterMap.Find( "CameraUp" );
    LUMEN_CHECK( CameraUp.HasValue() );
    if ( CameraUp )
    {
        LUMEN_CHECK_EQ( CameraUp->Offset, 64U );
        LUMEN_CHECK_EQ( CameraUp->Size, 16U );
        LUMEN_CHECK_EQ( CameraUp->BufferIndex, 0U );
    }
}

LUMEN_TEST( ShaderCompiler, ContentChangesInvalidateCache )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Shader.frag", FString( "#version 460 core\nvoid main() {}\n" ) );
    FShaderCompiler Compiler( MakeConfig( FileSystem ) );

    const FShaderCompileResult First  = Compiler.Compile( MakeInput( "Shader.frag" ) );
    const FShaderCompileResult Second = Compiler.Compile( MakeInput( "Shader.frag" ) );
    LUMEN_CHECK( First );
    LUMEN_CHECK( Second );
    if ( First and Second )
    {
        LUMEN_CHECK_EQ( ( *First )->ContentHash, ( *Second )->ContentHash );
    }

    FileSystem->AddFile( "Shader.frag", FString( "#version 460 core\nvoid main() { /* changed */ }\n" ) );
    const FShaderCompileResult Third = Compiler.Compile( MakeInput( "Shader.frag" ) );
    LUMEN_CHECK( Third );
    if ( First and Third )
    {
        LUMEN_CHECK_NOT_EQ( ( *First )->ContentHash, ( *Third )->ContentHash );
    }
    const FShaderCompileStats Stats = Compiler.GetAggregateStats();
    LUMEN_CHECK( Stats.CacheHits > 0U );
    LUMEN_CHECK( Stats.CacheMisses > 0U );
}

LUMEN_TEST( ShaderCompiler, WarnsOnMissingBindingSlotOutsideStrictMode )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Missing.frag", FString( "#version 460 core\n"
                                                  "layout( binding ) uniform highp sampler2D Source;\n"
                                                  "out vec4 OutColor;\n"
                                                  "void main() { OutColor = texture( Source, vec2( 0.0 ) ); }\n" ) );
    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    FShaderCompileInput Input = MakeInput( "Missing.frag" );
    Input.Flags |= EShaderCompileFlags::KeepPreprocessed;

    const FShaderCompileResult Result = Compiler.Compile( Input );
    LUMEN_CHECK( Result );
    if ( Result )
    {
        LUMEN_CHECK_EQ( ( *Result )->ResourceTable.Bindings.size(), 0U );
        const Bool HasWarning =
            Algo::AnyOf( ( *Result )->Diagnostics, [] ( const FShaderDiagnostic &InDiagnostic ) noexcept -> Bool
        {
            return InDiagnostic.Code == EShaderIssueCode::MissingBindingSlot and
                   InDiagnostic.Severity == EShaderDiagnosticSeverity::Warning and InDiagnostic.Line == 2U;
        } );
        LUMEN_CHECK( HasWarning );
    }

    Input.Flags             = EShaderCompileFlags::StrictMode;
    const auto StrictResult = Compiler.Compile( Input );
    LUMEN_CHECK( not StrictResult );
    if ( not StrictResult )
    {
        LUMEN_CHECK_EQ( std::move( StrictResult ).Error().Code, EShaderIssueCode::MissingBindingSlot );
    }
}

LUMEN_TEST( ShaderCompiler, RejectsOverflowingBindingSlot )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Overflow.frag", FString( "#version 460 core\n"
                                                   "layout( binding = 99999999999999999999 ) uniform sampler2D Source;\n"
                                                   "out vec4 OutColor;\n"
                                                   "void main() { OutColor = texture( Source, vec2( 0.0 ) ); }\n" ) );
    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    FShaderCompileInput Input = MakeInput( "Overflow.frag" );
    Input.Flags               = EShaderCompileFlags::StrictMode;

    const FShaderCompileResult Result = Compiler.Compile( Input );
    LUMEN_CHECK( not Result );
    if ( not Result )
    {
        LUMEN_CHECK_EQ( std::move( Result ).Error().Code, EShaderIssueCode::MissingBindingSlot );
    }
}

LUMEN_TEST( ShaderCompiler, KeepsSingleVersionDirectiveFromRoot )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Common.glsl", FString( "#version 450 core\nvec3 Tint() { return vec3( 1.0 ); }\n" ) );
    FileSystem->AddFile( "Main.frag", FString( "/*\n"
                                               "#version 100 core\n"
                                               "*/\n"
                                               "#version 460 core\n"
                                               "#include \"Common.glsl\"\n"
                                               "out vec4 OutColor;\n"
                                               "void main() { OutColor = vec4( Tint(), 1.0 ); }\n" ) );
    FShaderCompiler Compiler( MakeConfig( FileSystem ) );

    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Main.frag" ) );
    LUMEN_CHECK( Result );
    if ( Result )
    {
        const FString Source = SourceText( Result );
        LUMEN_CHECK_EQ( Source.find( "#version 460 core" ), 0U );
        LUMEN_CHECK( Source.find( "#version 460 core", 1U ) == FString::npos );
        LUMEN_CHECK( Source.find( "#version 450 core" ) == FString::npos );
    }
}

LUMEN_TEST( ShaderCompiler, ResolvesNestedIncludeRelativeToResolvedParent )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Common/Math.glsl", FString( "vec3 Tint() { return vec3( 1.0 ); }\n" ) );
    FileSystem->AddFile( "Common/Helpers.glsl", FString( "#include \"Math.glsl\"\nvec2 Helper() { return vec2( 0.0 ); }\n" ) );
    FileSystem->AddFile( "Main.frag", FString( "#version 460 core\n"
                                               "#include \"Common/Helpers.glsl\"\n"
                                               "out vec4 OutColor;\n"
                                               "void main() { OutColor = vec4( Tint(), Helper(), 0.0, 1.0 ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    FShaderCompileInput Input = MakeInput( "Main.frag" );
    Input.IncludeDirectories.push_back( "Source/Shaders" );

    const FShaderCompileResult Result = Compiler.Compile( Input );
    LUMEN_CHECK( Result );
    if ( Result )
    {
        const FString Source = SourceText( Result );
        LUMEN_CHECK( Source.find( "vec3 Tint()" ) != FString::npos );
        LUMEN_CHECK( Source.find( "vec2 Helper()" ) != FString::npos );
        LUMEN_CHECK_EQ( ( *Result )->Dependencies.size(), 3U );
    }
}

LUMEN_TEST( ShaderCompiler, KeepsSameNamedIncludesFromDifferentDirectories )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "A/Util.glsl", FString( "vec3 FromA() { return vec3( 1.0 ); }\n" ) );
    FileSystem->AddFile( "B/Util.glsl", FString( "vec3 FromB() { return vec3( 2.0 ); }\n" ) );
    FileSystem->AddFile( "Main.frag", FString( "#version 460 core\n"
                                               "#include \"A/Util.glsl\"\n"
                                               "#include \"B/Util.glsl\"\n"
                                               "out vec4 OutColor;\n"
                                               "void main() { OutColor = vec4( FromA() + FromB(), 1.0 ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Main.frag" ) );
    LUMEN_CHECK( Result );
    if ( Result )
    {
        const FString Source = SourceText( Result );
        LUMEN_CHECK( Source.find( "vec3 FromA()" ) != FString::npos );
        LUMEN_CHECK( Source.find( "vec3 FromB()" ) != FString::npos );
    }
}

LUMEN_TEST( ShaderCompiler, EmitsRepeatedIncludeInInactiveAndActiveBranches )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Common.glsl", FString( "vec3 Tint() { return vec3( 1.0 ); }\n" ) );
    FileSystem->AddFile( "Main.frag", FString( "#version 460 core\n"
                                               "#ifdef NEVER_DEFINED\n"
                                               "#include \"Common.glsl\"\n"
                                               "#endif\n"
                                               "#include \"Common.glsl\"\n"
                                               "out vec4 OutColor;\n"
                                               "void main() { OutColor = vec4( Tint(), 1.0 ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Main.frag" ) );
    LUMEN_CHECK( Result );
    if ( Result )
    {
        const FString Source = SourceText( Result );
        LUMEN_CHECK_EQ( CountOccurrences( Source, "vec3 Tint()" ), 2U );
    }
}

LUMEN_TEST( ShaderCompiler, ReflectsPrecisionQualifiedSampler )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Sampler.frag", FString( "#version 460 core\n"
                                                  "layout( binding = 3 ) uniform highp sampler2D Tex;\n"
                                                  "out vec4 OutColor;\n"
                                                  "void main() { OutColor = texture( Tex, vec2( 0.0 ) ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Sampler.frag" ) );
    LUMEN_CHECK( Result );
    if ( Result )
    {
        LUMEN_CHECK_EQ( ( *Result )->ResourceTable.Bindings.size(), 1U );
        if ( not( *Result )->ResourceTable.Bindings.empty() )
        {
            LUMEN_CHECK_EQ( ( *Result )->ResourceTable.Bindings.front().Slot, 3U );
        }
    }
}

LUMEN_TEST( ShaderCompiler, ReflectsMatrixAndArrayStd140Members )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Bad.frag", FString( "#version 460 core\n"
                                              "layout( std140, binding = 0 ) uniform LumenForward\n"
                                              "{\n"
                                              "    mat2 Rotation;\n"
                                              "    float Weights[8];\n"
                                              "};\n"
                                              "out vec4 OutColor;\n"
                                              "void main() { OutColor = vec4( 1.0 ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Bad.frag" ) );
    LUMEN_CHECK( Result );
    if ( Result )
    {
        const TOptional<FShaderParameterAllocation> Rotation = ( *Result )->ParameterMap.Find( "Rotation" );
        const TOptional<FShaderParameterAllocation> Weights  = ( *Result )->ParameterMap.Find( "Weights" );
        LUMEN_CHECK( Rotation.HasValue() );
        LUMEN_CHECK( Weights.HasValue() );
        if ( Rotation and Weights )
        {
            LUMEN_CHECK_EQ( Rotation->Size, 32U );
            LUMEN_CHECK_EQ( Rotation->Offset, 0U );
            LUMEN_CHECK_EQ( Weights->Offset, 32U );
            LUMEN_CHECK_EQ( Weights->Size, 128U );
        }
        LUMEN_CHECK_EQ( ( *Result )->ResourceTable.InlineConstantBytes, 160U );
    }
}

LUMEN_TEST( ShaderCompiler, RejectsUnknownStd140MemberType )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Unknown.frag", FString( "#version 460 core\n"
                                                  "layout( std140, binding = 0 ) uniform LumenForward\n"
                                                  "{\n"
                                                  "    dvec4 Unsupported;\n"
                                                  "};\n"
                                                  "out vec4 OutColor;\n"
                                                  "void main() { OutColor = vec4( 1.0 ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Unknown.frag" ) );
    LUMEN_CHECK( not Result );
    if ( not Result )
    {
        LUMEN_CHECK_EQ( std::move( Result ).Error().Code, EShaderIssueCode::ReflectionFailed );
    }
}

LUMEN_TEST( ShaderCompiler, WarnsWhenConditionalDirectivesAreReflected )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Conditional.frag", "#version 460 core\n"
                                             "#ifdef NEVER_DEFINED\n"
                                             "layout( binding = 0 ) uniform sampler2D Tex;\n"
                                             "#endif\n"
                                             "out vec4 OutColor;\n"
                                             "void main() { OutColor = vec4( 1.0 ); }\n" );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Conditional.frag" ) );
    LUMEN_CHECK( Result );
    if ( Result )
    {
        const Bool HasWarning =
            Algo::AnyOf( ( *Result )->Diagnostics, [] ( const FShaderDiagnostic &InDiagnostic ) noexcept -> Bool
        {
            return InDiagnostic.Code == EShaderIssueCode::ReflectionFailed and
                   InDiagnostic.Severity == EShaderDiagnosticSeverity::Warning;
        } );
        LUMEN_CHECK( HasWarning );
    }
}

LUMEN_TEST( ShaderCompiler, RejectsMalformedStd140ArrayDeclarator )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "MalformedArray.frag", "#version 460 core\n"
                                                "layout( std140, binding = 0 ) uniform LumenForward\n"
                                                "{\n"
                                                "    float Weights[];\n"
                                                "};\n"
                                                "void main() {}\n" );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "MalformedArray.frag" ) );
    LUMEN_CHECK( not Result );
    if ( not Result )
    {
        LUMEN_CHECK_EQ( std::move( Result ).Error().Code, EShaderIssueCode::ReflectionFailed );
    }
}

LUMEN_TEST( ShaderCompiler, RejectsOverflowingStd140ArraySize )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "OverflowingArray.frag", "#version 460 core\n"
                                                  "layout( std140, binding = 0 ) uniform LumenForward\n"
                                                  "{\n"
                                                  "    float Weights[268435456];\n"
                                                  "};\n"
                                                  "void main() {}\n" );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "OverflowingArray.frag" ) );
    LUMEN_CHECK( not Result );
    if ( not Result )
    {
        LUMEN_CHECK_EQ( std::move( Result ).Error().Code, EShaderIssueCode::ReflectionFailed );
    }
}

LUMEN_TEST( ShaderCompiler, RequiresExactBindingLayoutKey )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "BindingKey.frag", "#version 460 core\n"
                                            "layout( notbinding = 2 ) uniform sampler2D Source;\n"
                                            "void main() {}\n" );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    FShaderCompileInput Input = MakeInput( "BindingKey.frag" );
    Input.Flags               = EShaderCompileFlags::StrictMode;

    const FShaderCompileResult Result = Compiler.Compile( Input );
    LUMEN_CHECK( not Result );
    if ( not Result )
    {
        LUMEN_CHECK_EQ( std::move( Result ).Error().Code, EShaderIssueCode::MissingBindingSlot );
    }
}

LUMEN_TEST( ShaderCompiler, ConvertErrorPreservesDiagnosticsAndMapsCode )
{
    FShaderCompileError Error;
    Error.Code    = EShaderIssueCode::IncludeNotFound;
    Error.Message = FString( "Shader #include was not found: Missing.glsl" );
    Error.Diagnostics.push_back( MakeShaderDiagnostic( EShaderDiagnosticSeverity::Error, EShaderIssueCode::IncludeNotFound,
                                                       Error.Message, "Main.frag", 7U ) );
    Error.Diagnostics.push_back(
        MakeShaderDiagnostic( EShaderDiagnosticSeverity::Info, EShaderIssueCode::None, "Included from here.", "Root.frag", 3U ) );

    const FRenderExtensionError Converted = ConvertError( Internal::TErrorTag<FRenderExtensionError>{}, std::move( Error ) );
    LUMEN_CHECK_EQ( Converted.Code, ERenderExtensionErrorCode::InvalidDesc );
    LUMEN_CHECK( Converted.Message.find( "Missing.glsl" ) != FString::npos );
    LUMEN_CHECK( Converted.Message.find( "Main.frag:7" ) != FString::npos );
    LUMEN_CHECK( Converted.Message.find( "Root.frag:3" ) != FString::npos );
    LUMEN_CHECK( Converted.Message.find( "Included from here." ) != FString::npos );
}

LUMEN_TEST( ShaderCompiler, ConvertErrorMapsRemainingCategories )
{
    const FShaderCompileError Unsupported = MakeShaderError( EShaderIssueCode::UnsupportedFormat, "backend" );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<FRenderExtensionError>{}, FShaderCompileError( Unsupported ) ).Code,
                    ERenderExtensionErrorCode::CapabilityUnsupported );

    const FShaderCompileError Invalid = MakeShaderError( EShaderIssueCode::InvalidInput, "backend" );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<FRenderExtensionError>{}, FShaderCompileError( Invalid ) ).Code,
                    ERenderExtensionErrorCode::InvalidDesc );

    const FShaderCompileError Reflection = MakeShaderError( EShaderIssueCode::ReflectionFailed, "backend" );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<FRenderExtensionError>{}, FShaderCompileError( Reflection ) ).Code,
                    ERenderExtensionErrorCode::CreationFailed );
}

LUMEN_TEST( ShaderCompiler, MissingIncludeDiagnosticsSurviveConversion )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Main.frag", FString( "#version 460 core\n#include \"Missing.glsl\"\nvoid main() {}\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Main.frag" ) );
    LUMEN_CHECK( not Result );
    if ( Result ) [[unlikely]]
    {
        return;
    }

    FShaderCompileError Error = std::move( Result ).Error();
    LUMEN_CHECK_EQ( Error.Code, EShaderIssueCode::IncludeNotFound );
    LUMEN_CHECK( not Error.Diagnostics.empty() );

    const FRenderExtensionError Converted = ConvertError( Internal::TErrorTag<FRenderExtensionError>{}, std::move( Error ) );
    LUMEN_CHECK_EQ( Converted.Code, ERenderExtensionErrorCode::InvalidDesc );
    LUMEN_CHECK( Converted.Message.find( "Missing.glsl" ) != FString::npos );
    LUMEN_CHECK( Converted.Message.find( "Main.frag:2" ) != FString::npos );
}

LUMEN_TEST( ShaderCompiler, MalformedIncludeRecordsWarning )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Main.frag", FString( "#version 460 core\n#include Common.glsl\nvoid main() {}\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Main.frag" ) );
    LUMEN_CHECK( Result );
    if ( not Result ) [[unlikely]]
    {
        return;
    }

    const Bool HasWarning = Algo::AnyOf( ( *Result )->Diagnostics, [] ( const FShaderDiagnostic &InDiagnostic ) noexcept -> Bool
    {
        return InDiagnostic.Code == EShaderIssueCode::PreprocessorError and
               InDiagnostic.Severity == EShaderDiagnosticSeverity::Warning and InDiagnostic.Line == 2U and
               InDiagnostic.Message.find( "Malformed #include" ) != FString::npos;
    } );
    LUMEN_CHECK( HasWarning );
}

namespace
{

    [[nodiscard]] FShaderProgramDesc MakeLibraryProgram ( const FString &InName ) noexcept
    {
        FShaderProgramDesc Program;
        Program.Name             = InName;
        Program.VertexSourceFile = "Library.vert";
        Program.PixelSourceFile  = "Library.frag";
        Program.EntryPoint       = "main";
        return Program;
    }

} // namespace

LUMEN_TEST( ShaderProgramLibrary, CreatesBindingSetFromReflectedSampler )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Library.vert",
                         FString( "#version 460 core\n"
                                  "layout( std140, binding = 0 ) uniform LumenForward\n"
                                  "{\n"
                                  "    mat4 View;\n"
                                  "    mat4 Projection;\n"
                                  "    mat4 World;\n"
                                  "} Constants;\n"
                                  "layout( location = 0 ) in vec3 InPosition;\n"
                                  "void main() { gl_Position = Constants.Projection * Constants.View * Constants.World *\n"
                                  "                                  vec4( InPosition, 1.0 ); }\n" ) );
    FileSystem->AddFile( "Library.frag",
                         FString( "#version 460 core\n"
                                  "layout( std140, binding = 0 ) uniform LumenForward\n"
                                  "{\n"
                                  "    mat4 View;\n"
                                  "    mat4 Projection;\n"
                                  "    mat4 World;\n"
                                  "} Constants;\n"
                                  "layout( binding = 0 ) uniform sampler2D Source;\n"
                                  "layout( location = 0 ) out vec4 OutColor;\n"
                                  "void main() { OutColor = texture( Source, vec2( 0.0 ) ) + Constants.World[ 0 ]; }\n" ) );

    FCapturingShaderHost Host;
    FShaderProgramLibrary Library;
    const FRenderExtensionExpected Initialized =
        Library.Initialize( Host, TVector<FShaderProgramDesc>{ MakeLibraryProgram( "LibraryTest" ) }, MakeConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( Initialized );

    LUMEN_CHECK_EQ( Host.ShaderCount, 2U );
    LUMEN_CHECK_EQ( Host.PipelineCount, 1U );
    LUMEN_CHECK_EQ( Host.BindingSetCount, 1U );
    LUMEN_CHECK_EQ( Host.LastBindingLayoutDesc.Entries.size(), 1ULL );
    LUMEN_CHECK_EQ( Host.LastBindingLayoutDesc.Entries.front().Slot, 0U );
    LUMEN_CHECK_EQ( Host.LastBindingLayoutDesc.Entries.front().Type, ERenderBindingType::CombinedTextureSampler );
    LUMEN_CHECK_EQ( Host.LastBindingLayoutDesc.Entries.front().Stages, ERenderShaderStage::Pixel );
    LUMEN_CHECK_EQ( Host.LastPipelineLayoutDesc.BindingLayouts.size(), 1ULL );
    LUMEN_CHECK_EQ( Host.LastPipelineLayoutDesc.InlineConstants.front().Size, 192U );

    LUMEN_CHECK_TRUE( Library.FindPipeline( "LibraryTest" ).HasValue() );
    LUMEN_CHECK_TRUE( Library.FindBindingLayout( "LibraryTest" ).HasValue() );
    LUMEN_CHECK_TRUE( Library.FindBindingSet( "LibraryTest" ).HasValue() );
    const TOptional<FShaderCompileOutputRef> CompiledPixel =
        Library.FindCompiledShader( "LibraryTest", ERenderShaderStage::Pixel );
    LUMEN_CHECK_TRUE( CompiledPixel.HasValue() );
    if ( CompiledPixel )
    {
        LUMEN_CHECK_EQ( ( *CompiledPixel )->ResourceTable.InlineConstantBytes, 192U );
    }
}

LUMEN_TEST( ShaderProgramLibrary, SamplerLessProgramDeclaresNoBindingSet )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Library.vert",
                         FString( "#version 460 core\n"
                                  "layout( std140, binding = 0 ) uniform LumenForward\n"
                                  "{\n"
                                  "    mat4 View;\n"
                                  "    mat4 Projection;\n"
                                  "    mat4 World;\n"
                                  "} Constants;\n"
                                  "void main() { gl_Position = Constants.World * vec4( 0.0, 0.0, 0.0, 1.0 ); }\n" ) );
    FileSystem->AddFile( "Library.frag", FString( "#version 460 core\n"
                                                  "layout( location = 0 ) out vec4 OutColor;\n"
                                                  "void main() { OutColor = vec4( 1.0 ); }\n" ) );

    FCapturingShaderHost Host;
    FShaderProgramLibrary Library;
    const FRenderExtensionExpected Initialized =
        Library.Initialize( Host, TVector<FShaderProgramDesc>{ MakeLibraryProgram( "PlainTest" ) }, MakeConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( Initialized );

    LUMEN_CHECK_TRUE( Host.LastBindingLayoutDesc.Entries.empty() );
    LUMEN_CHECK_EQ( Host.BindingSetCount, 0U );
    LUMEN_CHECK_TRUE( Host.LastPipelineLayoutDesc.BindingLayouts.empty() );

    LUMEN_CHECK_TRUE( Library.FindPipeline( "PlainTest" ).HasValue() );
    LUMEN_CHECK_FALSE( Library.FindBindingLayout( "PlainTest" ).HasValue() );
    LUMEN_CHECK_FALSE( Library.FindBindingSet( "PlainTest" ).HasValue() );
}

LUMEN_TEST( ShaderCompiler, ReflectsStageInterfaceEntryPointAndInlineBlockIdentity )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Interface.vert", FString( "#version 460 core\n"
                                                    "layout( std140, binding = 0 ) uniform LumenForward\n"
                                                    "{\n"
                                                    "    mat4 View;\n"
                                                    "    mat4 Projection;\n"
                                                    "    mat4 World;\n"
                                                    "} Frame;\n"
                                                    "layout( location = 0 ) in vec3 InPosition;\n"
                                                    "layout( location = 1 ) in vec3 InColor;\n"
                                                    "layout( location = 0 ) out vec3 Color;\n"
                                                    "void main() { gl_Position = Frame.World * vec4( InPosition, 1.0 ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Interface.vert" ) );
    LUMEN_CHECK( Result );
    if ( not Result ) [[unlikely]]
    {
        return;
    }

    LUMEN_CHECK_EQ( ( *Result )->Inputs.size(), 2U );
    LUMEN_CHECK( ( *Result )->Inputs[0].Location and *( *Result )->Inputs[0].Location == 0U );
    LUMEN_CHECK( ( *Result )->Inputs[0].TypeName == "vec3" );
    LUMEN_CHECK( ( *Result )->Inputs[0].Name == "InPosition" );
    LUMEN_CHECK( ( *Result )->Inputs[1].Location and *( *Result )->Inputs[1].Location == 1U );
    LUMEN_CHECK_EQ( ( *Result )->Outputs.size(), 1U );
    LUMEN_CHECK( ( *Result )->Outputs[0].Location and *( *Result )->Outputs[0].Location == 0U );
    LUMEN_CHECK_TRUE( ( *Result )->bHasEntryPoint );
    LUMEN_CHECK_EQ( ( *Result )->ResourceTable.InlineConstantBytes, 192U );
    LUMEN_CHECK( ( *Result )->ResourceTable.InlineBlockName == "LumenForward" );
    LUMEN_CHECK( ( *Result )->ResourceTable.InlineBlockInstance == "Frame" );
    LUMEN_CHECK_TRUE( ( *Result )->ResourceTable.InlineBlockBinding.HasValue() );
}

LUMEN_TEST( ShaderCompiler, RejectsDuplicateStageInterfaceLocation )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Duplicate.vert", FString( "#version 460 core\n"
                                                    "layout( location = 0 ) in vec3 First;\n"
                                                    "layout( location = 0 ) in vec3 Second;\n"
                                                    "void main() { gl_Position = vec4( First, 1.0 ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Duplicate.vert" ) );
    LUMEN_CHECK( not Result );
    if ( Result ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( std::move( Result ).Error().Code, EShaderIssueCode::ReflectionFailed );
}

LUMEN_TEST( ShaderForwardValidation, AcceptsValidForwardProgram )
{
    const FShaderCompileStatus Result =
        ValidateForwardShaderProgram( "ForwardTest", MakeForwardVertexOutput(), MakeForwardPixelOutput() );
    LUMEN_CHECK_HAS_VALUE( Result );
}

LUMEN_TEST( ShaderForwardValidation, RejectsWrongInlineBlockName )
{
    FShaderCompileOutput Vertex          = MakeForwardVertexOutput();
    Vertex.ResourceTable.InlineBlockName = "SomethingElse";
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "LumenForward" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsWrongInlineBlockInstance )
{
    FShaderCompileOutput Vertex              = MakeForwardVertexOutput();
    Vertex.ResourceTable.InlineBlockInstance = "Constants";
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "Frame" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsMissingInlineBlockBinding )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    Vertex.ResourceTable.InlineBlockBinding.Reset();
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "binding = 0" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsMissingWorldMember )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    Vertex.ParameterMap         = FShaderParameterMap{};
    Vertex.ParameterMap.Add(
        "View", FShaderParameterAllocation{ .Name = "View", .BufferIndex = 0U, .Offset = 0U, .Size = 64U, .TypeName = "mat4" } );
    Vertex.ParameterMap.Add(
        "Projection",
        FShaderParameterAllocation{ .Name = "Projection", .BufferIndex = 0U, .Offset = 64U, .Size = 64U, .TypeName = "mat4" } );
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "World" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsShiftedProjectionMember )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    Vertex.ParameterMap         = FShaderParameterMap{};
    Vertex.ParameterMap.Add(
        "View", FShaderParameterAllocation{ .Name = "View", .BufferIndex = 0U, .Offset = 0U, .Size = 64U, .TypeName = "mat4" } );
    Vertex.ParameterMap.Add(
        "Projection",
        FShaderParameterAllocation{ .Name = "Projection", .BufferIndex = 0U, .Offset = 32U, .Size = 64U, .TypeName = "mat4" } );
    Vertex.ParameterMap.Add( "World", FShaderParameterAllocation{
                                          .Name = "World", .BufferIndex = 0U, .Offset = 128U, .Size = 64U, .TypeName = "mat4" } );
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "Projection" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsSplitForwardMembers )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    Vertex.ParameterMap         = FShaderParameterMap{};
    Vertex.ParameterMap.Add(
        "View", FShaderParameterAllocation{ .Name = "View", .BufferIndex = 0U, .Offset = 0U, .Size = 64U, .TypeName = "mat4" } );
    Vertex.ParameterMap.Add(
        "Projection",
        FShaderParameterAllocation{ .Name = "Projection", .BufferIndex = 0U, .Offset = 64U, .Size = 64U, .TypeName = "mat4" } );
    Vertex.ParameterMap.Add( "World", FShaderParameterAllocation{
                                          .Name = "World", .BufferIndex = 1U, .Offset = 128U, .Size = 64U, .TypeName = "mat4" } );
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "one `LumenForward` block" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsShiftedPixelBlockMember )
{
    FShaderCompileOutput Pixel = MakeForwardPixelOutput();
    Pixel.ParameterMap.Add( "World", FShaderParameterAllocation{
                                         .Name = "World", .BufferIndex = 0U, .Offset = 64U, .Size = 64U, .TypeName = "mat4" } );
    CheckForwardRejected( MakeForwardVertexOutput(), Pixel, "World" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsPixelBlockWithWrongIdentity )
{
    FShaderCompileOutput Pixel = MakeForwardPixelOutput();
    Pixel.ParameterMap.Add( "World", FShaderParameterAllocation{
                                         .Name = "World", .BufferIndex = 0U, .Offset = 128U, .Size = 64U, .TypeName = "mat4" } );
    Pixel.ResourceTable.InlineBlockName     = "LumenForward";
    Pixel.ResourceTable.InlineBlockInstance = "WrongFrame";
    Pixel.ResourceTable.InlineBlockBinding.Emplace( 0U );
    CheckForwardRejected( MakeForwardVertexOutput(), Pixel, "Frame" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsMissingColorAttribute )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    Vertex.Inputs               = {
        FShaderStageInterfaceAttribute{ .Location = TOptional<UInt32>( 0U ), .TypeName = "vec3", .Name = "InPosition" } };
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "location 0 and location 1" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsWrongColorAttributeType )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    Vertex.Inputs[1].TypeName   = "vec4";
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "forward interface" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsExtraVertexAttribute )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    Vertex.Inputs.push_back(
        FShaderStageInterfaceAttribute{ .Location = TOptional<UInt32>( 2U ), .TypeName = "vec3", .Name = "InNormal" } );
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "forward interface" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsUnmatchedFragmentInput )
{
    FShaderCompileOutput Pixel = MakeForwardPixelOutput();
    Pixel.Inputs.push_back(
        FShaderStageInterfaceAttribute{ .Location = TOptional<UInt32>( 1U ), .TypeName = "vec3", .Name = "ExtraIn" } );
    CheckForwardRejected( MakeForwardVertexOutput(), Pixel, "ExtraIn" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsVaryingTypeMismatch )
{
    FShaderCompileOutput Pixel = MakeForwardPixelOutput();
    Pixel.Inputs[0].TypeName   = "vec4";
    CheckForwardRejected( MakeForwardVertexOutput(), Pixel, "does not match" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsMissingVertexEntryPoint )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    Vertex.bHasEntryPoint       = false;
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "main" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsNonMainPixelEntryPoint )
{
    FShaderCompileOutput Pixel = MakeForwardPixelOutput();
    Pixel.EntryPoint           = "ShadeMain";
    CheckForwardRejected( MakeForwardVertexOutput(), Pixel, "main" );
}

LUMEN_TEST( ShaderCompiler, MissingEntryPointAndUnlocatedInputAreNotRecorded )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Plain.vert", FString( "#version 460 core\n"
                                                "in vec3 InPosition;\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Plain.vert" ) );
    LUMEN_CHECK( Result );
    if ( not Result ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_FALSE( ( *Result )->bHasEntryPoint );
    LUMEN_CHECK_TRUE( ( *Result )->Inputs.empty() );
}

LUMEN_TEST( ShaderCompiler, ReflectsMacroNamedInterfaceLocation )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "MacroLocation.vert", FString( "#version 460 core\n"
                                                        "#define MY_LOCATION 1\n"
                                                        "layout( location = MY_LOCATION ) in vec3 InNormal;\n"
                                                        "void main() { gl_Position = vec4( InNormal, 1.0 ); }\n" ) );

    /**
     * INFO: The engine header names its attribute locations with object-like defines and the
     *       preprocessor does not expand layout qualifiers, so reflection resolves them here.
     */

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "MacroLocation.vert" ) );
    LUMEN_CHECK( Result );
    if ( not Result ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Result )->Inputs.size(), 1U );
    LUMEN_CHECK( ( *Result )->Inputs[0].Location and *( *Result )->Inputs[0].Location == 1U );
}

LUMEN_TEST( ShaderCompiler, ReflectsInterpolationQualifiedInterfaceTypes )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Flat.vert", FString( "#version 460 core\n"
                                               "layout( location = 0 ) out flat vec3 Color;\n"
                                               "layout( location = 1 ) out noperspective vec3 Plain;\n"
                                               "void main() { gl_Position = vec4( 1.0 ); }\n" ) );

    /**
     * INFO: Interpolation qualifiers precede the type; reflection must skip them instead
     *       of recording `flat` as the type name and `vec3` as the declarator name.
     */

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Flat.vert" ) );
    LUMEN_CHECK( Result );
    if ( not Result ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Result )->Outputs.size(), 2U );
    LUMEN_CHECK( ( *Result )->Outputs[0].TypeName == "vec3" );
    LUMEN_CHECK( ( *Result )->Outputs[0].Name == "Color" );
    LUMEN_CHECK( ( *Result )->Outputs[1].TypeName == "vec3" );
    LUMEN_CHECK( ( *Result )->Outputs[1].Name == "Plain" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsUnlocatedAttribute )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    Vertex.Inputs.push_back(
        FShaderStageInterfaceAttribute{ .Location = TOptional<UInt32>{}, .TypeName = "vec3", .Name = "InExtra" } );
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "forward interface" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsPairedUnlocatedVaryings )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    FShaderCompileOutput Pixel  = MakeForwardPixelOutput();
    Vertex.Outputs[0].Location.Reset();
    Pixel.Inputs[0].Location.Reset();
    CheckForwardRejected( Vertex, Pixel, "must declare a location" );
}

LUMEN_TEST( ShaderForwardValidation, RejectsMembersOutsideForwardBlock )
{
    FShaderCompileOutput Vertex = MakeForwardVertexOutput();
    Vertex.ParameterMap         = FShaderParameterMap{};
    Vertex.ParameterMap.Add(
        "View", FShaderParameterAllocation{ .Name = "View", .BufferIndex = 1U, .Offset = 0U, .Size = 64U, .TypeName = "mat4" } );
    Vertex.ParameterMap.Add(
        "Projection",
        FShaderParameterAllocation{ .Name = "Projection", .BufferIndex = 1U, .Offset = 64U, .Size = 64U, .TypeName = "mat4" } );
    Vertex.ParameterMap.Add( "World", FShaderParameterAllocation{
                                          .Name = "World", .BufferIndex = 1U, .Offset = 128U, .Size = 64U, .TypeName = "mat4" } );
    CheckForwardRejected( Vertex, MakeForwardPixelOutput(), "must be members of" );
}

LUMEN_TEST( ShaderCompiler, ReflectsUnlocatedLayoutInterfaceWithoutLocation )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Unlocated.vert", FString( "#version 460 core\n"
                                                    "layout( flat ) out vec3 Color;\n"
                                                    "void main() { gl_Position = vec4( 1.0 ); }\n" ) );

    /**
     * INFO: A layout qualifier without a location is legal GLSL (the driver assigns the
     *       slot), so generic compilation records it unlocated instead of failing; only
     *       the forward validator rejects it.
     */

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( MakeInput( "Unlocated.vert" ) );
    LUMEN_CHECK( Result );
    if ( not Result ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Result )->Outputs.size(), 1U );
    LUMEN_CHECK_FALSE( ( *Result )->Outputs[0].Location.HasValue() );
}

LUMEN_TEST( ShaderCompiler, ReflectsStorageImagesAndTheDeclaredKernel )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Kernel.comp", FString( "/**\n"
                                                 " * #pragma lumen_kernel Commented\n"
                                                 " */\n"
                                                 "#version 460 core\n"
                                                 "#pragma lumen_kernel Trace\n"
                                                 "#pragma lumen_program Display\n"
                                                 "#pragma lumen_program Sky\n"
                                                 "#define TARGET_UNIT 3\n"
                                                 "layout( local_size_x = 8, local_size_y = 8 ) in;\n"
                                                 "layout( binding = 0, rgba32ui ) uniform uimage2D History;\n"
                                                 "layout( binding = TARGET_UNIT, rgba8 ) readonly uniform image2D Albedo;\n"
                                                 "layout( binding = 1 ) uniform sampler2D Noise;\n"
                                                 "void main () {}\n" ) );

    FShaderCompileInput Input = MakeInput( "Kernel.comp" );
    Input.Stage               = ERenderShaderStage::Compute;
    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    const FShaderCompileResult Result = Compiler.Compile( Input );
    LUMEN_CHECK( Result );
    if ( not Result ) [[unlikely]]
    {
        return;
    }

    /**
     * INFO: The role comes from the directive that opens its line; the mention in the comment declares nothing. An
     *       image is not a sampler: each keeps its own list, because the two unit spaces are separate.
     */

    const FShaderCompileOutput &Output = **Result;
    LUMEN_CHECK_EQ( Output.Stage, ERenderShaderStage::Compute );
    LUMEN_CHECK( Output.KernelName == "Trace" );
    LUMEN_CHECK_EQ( Output.ProgramNames.size(), 2U );
    LUMEN_CHECK( Output.ProgramNames[0] == "Display" and Output.ProgramNames[1] == "Sky" );
    LUMEN_CHECK_EQ( Output.ResourceTable.Bindings.size(), 1U );
    LUMEN_CHECK_EQ( Output.ResourceTable.StorageImages.size(), 2U );
    LUMEN_CHECK( Output.ResourceTable.StorageImages[0].Name == "History" );
    LUMEN_CHECK_EQ( Output.ResourceTable.StorageImages[0].Slot, 0U );
    LUMEN_CHECK_FALSE( Output.ResourceTable.StorageImages[0].bReadOnly );
    LUMEN_CHECK( Output.ResourceTable.StorageImages[1].Name == "Albedo" );
    LUMEN_CHECK_EQ( Output.ResourceTable.StorageImages[1].Slot, 3U );
    LUMEN_CHECK_TRUE( Output.ResourceTable.StorageImages[1].bReadOnly );
}

LUMEN_TEST( ShaderCompiler, RequiresExplicitImageBindingInStrictMode )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Unbound.comp", FString( "#version 460 core\n"
                                                  "layout( local_size_x = 8 ) in;\n"
                                                  "layout( rgba8 ) uniform image2D Target;\n"
                                                  "void main () {}\n" ) );

    FShaderCompileInput Input = MakeInput( "Unbound.comp" );
    Input.Stage               = ERenderShaderStage::Compute;
    Input.Flags               = EShaderCompileFlags::StrictMode;
    FShaderCompiler Compiler( MakeConfig( FileSystem ) );
    FShaderCompileResult Result = Compiler.Compile( Input );
    LUMEN_CHECK_FALSE( Result.HasValue() );
    if ( Result ) [[unlikely]]
    {
        return;
    }
    const FShaderCompileError Error = std::move( Result ).Error();
    LUMEN_CHECK_EQ( Error.Code, EShaderIssueCode::MissingBindingSlot );
    LUMEN_CHECK( Error.Message.find( "storage image" ) != FString::npos );
}

} // namespace Lumen
