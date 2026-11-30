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

Lumen::FRenderExtensionError Lumen::ConvertError ( Internal::TErrorTag<FRenderExtensionError>,
                                                   FShaderCompileError &&InError ) noexcept
{
    return { .Code = ERenderExtensionErrorCode::CreationFailed, .Message = std::move( InError.Message ) };
}
