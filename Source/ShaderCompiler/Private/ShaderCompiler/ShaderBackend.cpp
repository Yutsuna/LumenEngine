/**
 * @file ShaderBackend.cpp
 * @brief Implements the GLSL-source backend.
 */

#include <ShaderCompiler/ShaderSourceBackend.hpp>
#include <Templates/Hash.hpp>

/**
 * Public
 */

Lumen::FStringView Lumen::FShaderSourceBackend::GetName () const noexcept
{
    return "GLSLSource";
}

/* */

Lumen::ERenderShaderFormat Lumen::FShaderSourceBackend::GetOutputFormat () const noexcept
{
    return ERenderShaderFormat::Source;
}

/* */

Lumen::Bool Lumen::FShaderSourceBackend::Supports ( const ERenderShaderStage InStage,
                                                    const EShaderLanguage InLanguage ) const noexcept
{
    return InLanguage == EShaderLanguage::GLSL and
           ( InStage == ERenderShaderStage::Vertex or InStage == ERenderShaderStage::Pixel or
             InStage == ERenderShaderStage::Compute );
}

/* */

Lumen::FShaderCompileOwnedResult
Lumen::FShaderSourceBackend::Translate ( const FShaderCompileInput &InInput,
                                         const FShaderPreprocessOutput &InPreprocessed ) const noexcept
{
    if ( not Supports( InInput.Stage, InInput.Language ) )
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::UnsupportedFormat,
                                                "GLSL source backend does not support this stage/language pair." ) );
    }

    /**
     * INFO: Translates the shader source into a GLSL source string.
     */

    FShaderCompileOutput Owned;
    Owned.Format     = ERenderShaderFormat::Source;
    Owned.Stage      = InInput.Stage;
    Owned.EntryPoint = InInput.EntryPoint;

    /**
     * INFO: Copies the preprocessed source into the output code.
     */

    const Byte *Begin = reinterpret_cast<const Byte *>( InPreprocessed.Source.data() );
    Owned.Code.assign( Begin, Begin + InPreprocessed.Source.size() );
    Owned.ContentHash       = FHash::StringHash( InPreprocessed.Source );
    Owned.Stats.SourceBytes = InPreprocessed.Source.size();
    Owned.Stats.OutputBytes = Owned.Code.size();

    return Owned;
}
