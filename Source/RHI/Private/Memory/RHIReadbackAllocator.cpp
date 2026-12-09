/**
 * @file RHIReadbackAllocator.cpp
 * @brief Implements mapped readback ring allocation over an RHI buffer.
 */

#include "RHIReadbackAllocator.hpp"

#include <Templates/Expected.hpp>
#include <Templates/Hash.hpp>

/**
 * Public
 */

Lumen::RHI::FRHIReadbackAllocator::FRHIReadbackAllocator ( TSharedRef<IRHIBuffer> InBuffer, const FRHIObjectId InId ) noexcept
    : Identity( InId, FHash::TypeHash<FRHIReadbackAllocator>() ), Buffer( std::move( InBuffer ) ), Ring( Buffer->GetDesc().Size ),
      Capacity( static_cast<USize>( Buffer->GetDesc().Size ) )
{
    /* */
}

/* */

LUMEN_RHI_OBJECT_FORWARDERS( RHI, FRHIReadbackAllocator )

/* */

Lumen::TExpected<Lumen::RHI::FRHIAllocation, Lumen::RHI::FRHIError>
Lumen::RHI::FRHIReadbackAllocator::Allocate ( const FRHIAllocationDesc &InDesc ) noexcept
{
    FRHIAllocationDesc ReadbackDesc = InDesc;
    ReadbackDesc.MemoryClass        = ERHIMemoryClass::Readback;

    LUMEN_EXPECT( Result, Ring.Allocate( ReadbackDesc ) );
    IssuedAllocations.emplace( Result.Id.GetValue(), Result );
    return Result;
}

/* */

Lumen::RHI::FRHIExpected
Lumen::RHI::FRHIReadbackAllocator::ValidateAllocation ( const FRHIAllocation &InAllocation ) const noexcept
{
    if ( not InAllocation.IsValid() )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Readback allocation is invalid" ) );
    }
    if ( InAllocation.MemoryClass != ERHIMemoryClass::Readback )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Readback mapping requires a Readback memory class" ) );
    }
    const auto Issued = IssuedAllocations.find( InAllocation.Id.GetValue() );
    if ( Issued == IssuedAllocations.end() )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Readback allocation was not issued by this allocator" ) );
    }
    const FRHIAllocation &IssuedAllocation = Issued->second;
    if ( IssuedAllocation.Offset != InAllocation.Offset or IssuedAllocation.Size != InAllocation.Size or
         IssuedAllocation.Alignment != InAllocation.Alignment or IssuedAllocation.MemoryClass != InAllocation.MemoryClass or
         IssuedAllocation.Heap != InAllocation.Heap )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Readback allocation does not match the issued allocation" ) );
    }
    if ( InAllocation.Offset > Capacity or InAllocation.Size > Capacity - static_cast<USize>( InAllocation.Offset ) )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Readback range exceeds storage" ) );
    }
    return {};
}

/* */

Lumen::TExpected<Lumen::RHI::FRHIReadbackAllocation, Lumen::RHI::FRHIError>
Lumen::RHI::FRHIReadbackAllocator::Map ( const FRHIAllocation &InAllocation ) noexcept
{
    LUMEN_TRY_EXPECT_ERROR( ValidateAllocation( InAllocation ) );

    return Buffer->Map( InAllocation.Offset, InAllocation.Size )
        .Transform( [&InAllocation] ( const TSpan<Byte> &InMapped ) noexcept -> FRHIReadbackAllocation
    {
        return FRHIReadbackAllocation{ .Allocation = InAllocation, .MappedData = InMapped };
    } );
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIBuffer>, Lumen::RHI::FRHIError>
Lumen::RHI::FRHIReadbackAllocator::GetBuffer ( const FRHIAllocation &InAllocation ) noexcept
{
    LUMEN_TRY_EXPECT_ERROR( ValidateAllocation( InAllocation ) );

    return Buffer;
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIReadbackAllocator::Free ( const FRHIAllocation &InAllocation ) noexcept
{
    LUMEN_TRY_EXPECT_ERROR( ValidateAllocation( InAllocation ) );
    LUMEN_TRY_EXPECT_ERROR( Ring.Free( InAllocation ) );

    IssuedAllocations.erase( InAllocation.Id.GetValue() );
    return {};
}
