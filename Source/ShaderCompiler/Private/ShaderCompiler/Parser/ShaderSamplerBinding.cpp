/**
 * @file ShaderSamplerBinding.cpp
 * @brief Implements sampler, storage-buffer and storage-image resource registration.
 */

#include <Core/CoreDefinitions.hpp>

#include <Templates/Expected.hpp>

#include <ShaderCompiler/Parser/ShaderSamplerBinding.hpp>

/**
 * Private
 */

namespace
{

Lumen::FShaderCompileStatus HandleMissingBindingSlot ( const Lumen::FStringView InPrefix,
                                                       const Lumen::FStringView InName,
                                                       const Lumen::FShaderSourceLocation &InLocation,
                                                       const Lumen::EShaderCompileFlags InFlags,
                                                       Lumen::TVector<Lumen::FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    Lumen::FString Message( InPrefix );
    Message.append( InName.data(), InName.size() );
    if ( Lumen::HasAnyFlags( InFlags, Lumen::EShaderCompileFlags::StrictMode ) )
    {
        return Lumen::MakeUnexpected( Lumen::MakeShaderError( Lumen::EShaderIssueCode::MissingBindingSlot, Message ) );
    }
    OutDiagnostics.push_back( Lumen::MakeShaderDiagnostic( Lumen::EShaderDiagnosticSeverity::Warning,
                                                           Lumen::EShaderIssueCode::MissingBindingSlot, Message, InLocation.File,
                                                           InLocation.Line ) );
    return {};
}

} // namespace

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
        return HandleMissingBindingSlot( "Missing binding slot for sampler: ", InName, InLocation, InFlags, OutDiagnostics );
    }

    FShaderResourceBinding Binding;
    Binding.Slot = *InSlot;
    Binding.Name = FString( InName );
    OutResources.Bindings.push_back( std::move( Binding ) );
    return {};
}

/* */

Lumen::FShaderCompileStatus Lumen::RecordShaderStorageBufferBinding ( const FStringView InName,
                                                                      const TOptional<UInt32> InSlot,
                                                                      const Bool bInReadOnly,
                                                                      const FShaderSourceLocation &InLocation,
                                                                      const EShaderCompileFlags InFlags,
                                                                      FShaderResourceTable &OutResources,
                                                                      TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    if ( not InSlot )
    {
        return HandleMissingBindingSlot( "Missing binding slot for storage buffer: ", InName, InLocation, InFlags,
                                         OutDiagnostics );
    }

    FShaderStorageBufferBinding Binding;
    Binding.Slot      = *InSlot;
    Binding.Name      = FString( InName );
    Binding.bReadOnly = bInReadOnly;
    OutResources.StorageBuffers.push_back( std::move( Binding ) );
    return {};
}

/* */

Lumen::FShaderCompileStatus Lumen::RecordShaderStorageImageBinding ( const FStringView InName,
                                                                     const TOptional<UInt32> InSlot,
                                                                     const Bool bInReadOnly,
                                                                     const FShaderSourceLocation &InLocation,
                                                                     const EShaderCompileFlags InFlags,
                                                                     FShaderResourceTable &OutResources,
                                                                     TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    if ( not InSlot )
    {
        return HandleMissingBindingSlot( "Missing binding slot for storage image: ", InName, InLocation, InFlags,
                                         OutDiagnostics );
    }

    FShaderStorageImageBinding Binding;
    Binding.Slot      = *InSlot;
    Binding.Name      = FString( InName );
    Binding.bReadOnly = bInReadOnly;
    OutResources.StorageImages.push_back( std::move( Binding ) );
    return {};
}
