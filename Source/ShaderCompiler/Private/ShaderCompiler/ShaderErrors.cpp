/**
 * @file ShaderErrors.cpp
 * @brief Structured shader compilation error construction.
 */

#include <String/StringUtils.hpp>

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

/**
 * Public
 */

Lumen::FShaderCompileError Lumen::MakeShaderError ( const EShaderIssueCode InCode, const FStringView InMessage ) noexcept
{
    FShaderCompileError Error;
    Error.Code    = InCode;
    Error.Message = FString( InMessage );
    return Error;
}

/* */

Lumen::FShaderCompileError
Lumen::MakeShaderError ( const EShaderIssueCode InCode, const FStringView InPrefix, const FStringView InSubject ) noexcept
{
    FShaderCompileError Error = MakeShaderError( InCode, InPrefix );
    Error.Message.append( InSubject.data(), InSubject.size() );
    return Error;
}

/* */

Lumen::FShaderDiagnostic Lumen::MakeShaderDiagnostic ( const EShaderDiagnosticSeverity InSeverity,
                                                       const EShaderIssueCode InCode,
                                                       const FStringView InMessage,
                                                       const FStringView InFile,
                                                       const UInt32 InLine ) noexcept
{
    FShaderDiagnostic Diagnostic;
    Diagnostic.Severity   = InSeverity;
    Diagnostic.Code       = InCode;
    Diagnostic.Message    = FString( InMessage );
    Diagnostic.SourceFile = FString( InFile );
    Diagnostic.Line       = InLine;
    return Diagnostic;
}

/* */

Lumen::FRenderExtensionError Lumen::ConvertError ( Internal::TErrorTag<FRenderExtensionError> LUMEN_UNUSED ErrorTag,
                                                   FShaderCompileError &&InError ) noexcept
{
    /**
     * INFO: Exhaustive category mapping: input-side failures keep their invalid-input
     *       nature, an unsupported backend capability stays visible, the rest is a
     *       creation failure. No code is collapsed without a target equivalent.
     */
    ERenderExtensionErrorCode Code = ERenderExtensionErrorCode::CreationFailed;
    switch ( InError.Code )
    {
    case EShaderIssueCode::InvalidInput:
    case EShaderIssueCode::SourceNotFound:
    case EShaderIssueCode::IncludeNotFound:
    case EShaderIssueCode::IncludeDepthExceeded:
    case EShaderIssueCode::IncludeCycle:
    case EShaderIssueCode::MissingBindingSlot:
    case EShaderIssueCode::PreprocessorError:
        Code = ERenderExtensionErrorCode::InvalidDesc;
        break;
    case EShaderIssueCode::UnsupportedFormat:
        Code = ERenderExtensionErrorCode::CapabilityUnsupported;
        break;
    case EShaderIssueCode::None:
    case EShaderIssueCode::ReflectionFailed:
    case EShaderIssueCode::BackendRejected:
    case EShaderIssueCode::CacheCorrupted:
    case EShaderIssueCode::InternalFailure:
        Code = ERenderExtensionErrorCode::CreationFailed;
        break;
    }

    /**
     * INFO: The extension error has no diagnostic channel, so the located diagnostics
     *       (include stack, source positions) are folded into the message instead of
     *       being dropped: the terminal log downstream sees the full chain.
     */
    FString Message = std::move( InError.Message );
    if ( not InError.Diagnostics.empty() )
    {
        Message += " [";
        Bool bFirstDiagnostic = true;
        for ( const FShaderDiagnostic &Diagnostic : InError.Diagnostics )
        {
            if ( not bFirstDiagnostic )
            {
                Message += "; ";
            }
            bFirstDiagnostic = false;
            if ( not Diagnostic.SourceFile.empty() )
            {
                Message += Diagnostic.SourceFile;
                Message += ':';
                Message += ToString( static_cast<UInt64>( Diagnostic.Line ) );
                Message += ": ";
            }
            Message += Diagnostic.Message;
        }
        Message += ']';
    }

    return { .Code = Code, .Message = std::move( Message ) };
}
