/**
 * @file RHIShaderDesc.cpp
 * @brief Implements shader descriptor validation.
 */

#include <RHI/Shaders/RHIShaderDesc.hpp>
Lumen::RHI::FRHIExpected Lumen::RHI::FRHIShaderDesc::Validate () const noexcept
{
    const UInt32 StageBits = static_cast<UInt32>( Stage );
    if ( StageBits == 0U or ( StageBits & ( StageBits - 1U ) ) != 0U or EntryPoint.empty() or
         not IsKnownRHIShaderFormat( Format ) )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidShader( "Invalid shader description" ) );
    }
    LUMEN_TRY_EXPECT_ERROR( Reflection.Validate() );
    return {};
}
