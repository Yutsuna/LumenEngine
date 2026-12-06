/**
 * @file ShaderSamplerBinding.cpp
 * @brief Implements sampler resource registration.
 */

#include <Core/CoreDefinitions.hpp>

#include <Templates/Expected.hpp>

#include <ShaderCompiler/Parser/ShaderSamplerBinding.hpp>

/**
 * Public
 */

Lumen::FShaderCompileStatus Lumen::RecordShaderSamplerBinding ( const FStringView InName,
                                                                const TOptional<UInt32> InSlot,
                                                                const FShaderSourceLocation &InLocation,
                                                                const EShaderCompileFlags InFlags,
                                                                FShaderResourceTable &OutResources,
                                                                TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    if ( not InSlot )
    {
        FString Message{ "Missing binding slot for sampler: " };
        Message.append( InName.data(), InName.size() );
        if ( HasAnyFlags( InFlags, EShaderCompileFlags::StrictMode ) )
        {
            return MakeUnexpected( MakeShaderError( EShaderIssueCode::MissingBindingSlot, Message ) );
        }
        OutDiagnostics.push_back( MakeShaderDiagnostic( EShaderDiagnosticSeverity::Warning, EShaderIssueCode::MissingBindingSlot,
                                                        Message, InLocation.File, InLocation.Line ) );
        return {};
    }

    FShaderResourceBinding Binding;
    Binding.Slot = *InSlot;
    Binding.Name = FString( InName );
    OutResources.Bindings.push_back( std::move( Binding ) );
    return {};
}
