/**
 * @file ShaderStageContract.inl
 * @brief Implements the generic checks of a stage's resources.
 */

#pragma once

#include <ShaderCompiler/ShaderStageContract.hpp>
#include <format>

/**
 * Public
 */

template <typename TProgramDesc>
Lumen::FInlineBlockContract Lumen::MakeInlineBlockContract ( const TProgramDesc &InDesc, const UInt32 InMinBytes ) noexcept
{
    return { .Name     = InDesc.InlineBlockName,
             .Instance = InDesc.InlineBlockInstance,
             .Binding  = InDesc.InlineBlockBinding,
             .MinBytes = InMinBytes };
}

/* */

template <typename BindingType>
Lumen::FShaderCompileStatus Lumen::ValidateStageSlots ( const FShaderProgramSubject &InProgram,
                                                        const FStringView InStageLabel,
                                                        const FStringView InResourceLabel,
                                                        const TVector<BindingType> &InBindings,
                                                        const UInt32 InSlotCount ) noexcept
{
    for ( USize Index = 0ULL; Index < InBindings.size(); ++Index )
    {
        FStringView Violation;
        if ( InBindings[Index].Slot >= InSlotCount )
        {
            Violation = " outside the units of the program contract.";
        }
        for ( USize Other = Index + 1ULL; Other < InBindings.size(); ++Other )
        {
            if ( InBindings[Index].Slot == InBindings[Other].Slot )
            {
                Violation = " on a slot another one already uses.";
            }
        }
        if ( not Violation.empty() ) [[unlikely]]
        {
            FString Message =
                std::format( "{} declares the {} '{}'{}", InStageLabel, InResourceLabel, InBindings[Index].Name, Violation );
            return MakeUnexpected( MakeProgramError( InProgram, std::move( Message ) ) );
        }
    }
    return {};
}
