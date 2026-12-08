/**
 * @file ShaderCompilerTests.cpp
 * @brief Functional tests for preprocessing, reflection and caching.
 */

#include <Tests/UnitTest.hpp>

#include <Algo/Any.hpp>
#include <Filesystem/MemoryFileSystem.hpp>
#include <ShaderCompiler/ShaderCompiler.hpp>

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
                                                    "layout( std140, binding = 0 ) uniform UniformBlock0\n"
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
                                              "layout( std140, binding = 0 ) uniform UniformBlock0\n"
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
                                                  "layout( std140, binding = 0 ) uniform UniformBlock0\n"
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
                                                "layout( std140, binding = 0 ) uniform UniformBlock0\n"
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
                                                  "layout( std140, binding = 0 ) uniform UniformBlock0\n"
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

} // namespace Lumen
