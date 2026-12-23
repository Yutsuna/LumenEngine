/**
 * @file RHICapabilities.cpp
 * @brief Implements capability queries and validation.
 */

#include <RHI/Types/RHICapabilities.hpp>

#include <Algo/Any.hpp>

/**
 * Public
 */

Lumen::Bool Lumen::RHI::FRHICapabilities::Supports ( const ERHICapabilityFlags InRequired ) const noexcept
{
    return ( Features & InRequired ) == InRequired;
}

/* */

Lumen::Bool Lumen::RHI::FRHICapabilities::Supports ( const ERHIShaderFormat InFormat ) const noexcept
{
    return Algo::AnyOf( ShaderFormats, [InFormat] ( const ERHIShaderFormat Format )
    {
        return Format == InFormat;
    } );
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHI::FRHICapabilities::Validate () const noexcept
{
    constexpr UInt64 KnownMask = ( 1ULL << 18U ) - 1ULL;
    const UInt64 RawFeatures   = static_cast<UInt64>( Features );

    if ( ( RawFeatures & ~KnownMask ) != 0ULL ) [[unlikely]]
    {
        return MakeUnexpected<FRHIError>(
            MakeRHIUnsupported( ERHIErrorCondition::Capability, "Unknown capability bits are set" ) );
    }

    /**
     * INFO: Shader formats must be known and unique
     */

    for ( USize First = 0U; First < ShaderFormats.size(); ++First )
    {
        if ( not IsKnownRHIShaderFormat( ShaderFormats[First] ) )
        {
            return MakeUnexpected<FRHIError>(
                MakeRHIUnsupported( ERHIErrorCondition::Shader, "Unknown shader format is advertised" ) );
        }
        for ( USize Second = First + 1U; Second < ShaderFormats.size(); ++Second )
        {
            if ( ShaderFormats[First] == ShaderFormats[Second] )
            {
                return MakeUnexpected<FRHIError>(
                    MakeRHIUnsupported( ERHIErrorCondition::Shader, "Shader formats must not contain duplicates" ) );
            }
        }
    }
    return {};
}
