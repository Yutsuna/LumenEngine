/**
 * @file ShaderCompilerTypes.inl
 * @brief Inline implementations for shader compilation value types.
 */

#pragma once

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

/**
 * Public
 */

inline Lumen::FShaderCompilerEnvironment &Lumen::FShaderCompilerEnvironment::SetDefine ( const FStringView InName,
                                                                                         const FStringView InValue ) noexcept
{
    Definitions.insert_or_assign( FString( InName ), FString( InValue ) );
    return *this;
}

/* */

inline Lumen::TOptional<Lumen::FString> Lumen::FShaderCompilerEnvironment::FindDefine ( const FStringView InName ) const noexcept
{
    const auto Iterator = Definitions.find( FString( InName ) );
    if ( Iterator == Definitions.end() )
    {
        return {};
    }
    return TOptional<FString>( Iterator->second );
}

/* */

inline Lumen::Bool Lumen::FShaderParameterMap::Add ( const FStringView InName,
                                                     const FShaderParameterAllocation &InAllocation ) noexcept
{
    const FString Key( InName );
    if ( Allocations.contains( Key ) )
    {
        return false;
    }
    Allocations.emplace( Key, InAllocation );
    return true;
}

/* */

inline Lumen::TOptional<Lumen::FShaderParameterAllocation>
Lumen::FShaderParameterMap::Find ( const FStringView InName ) const noexcept
{
    const auto Iterator = Allocations.find( FString( InName ) );
    if ( Iterator == Allocations.end() )
    {
        return {};
    }
    return TOptional<FShaderParameterAllocation>( Iterator->second );
}

/* */

inline Lumen::USize Lumen::FShaderParameterMap::Size () const noexcept
{
    return Allocations.size();
}

/* */

inline const Lumen::TMap<Lumen::FString, Lumen::FShaderParameterAllocation> &
Lumen::FShaderParameterMap::GetAllocations () const noexcept
{
    return Allocations;
}
