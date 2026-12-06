/**
 * @file ShaderErrors.cpp
 * @brief Structured shader compilation error construction.
 */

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
    return { .Code = ERenderExtensionErrorCode::CreationFailed, .Message = std::move( InError.Message ) };
}
