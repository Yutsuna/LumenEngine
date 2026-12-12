/**
 * @file PrimitiveFactoryTests.cpp
 * @brief Functional tests of the engine primitive mesh factory (normals and winding).
 */

#include <Engine/Modules/EnginePrimitiveFactory.hpp>
#include <Maths/Scalar.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    using Runtime::Internal::FGeneratedPrimitive;
    using Runtime::Internal::GeneratePrimitive;

    /** @brief Whether every triangle faces its first vertex' authored normal (CCW from outside). */
    [[nodiscard]] Bool AllTrianglesFaceOutward ( const FGeneratedPrimitive &InMesh ) noexcept
    {
        const USize TriangleCount = InMesh.Indices.size() / 3ULL;
        for ( USize TriangleIndex = 0ULL; TriangleIndex < TriangleCount; ++TriangleIndex )
        {
            const UInt32 FirstIndex       = InMesh.Indices[TriangleIndex * 3ULL];
            const UInt32 SecondIndex      = InMesh.Indices[TriangleIndex * 3ULL + 1ULL];
            const UInt32 ThirdIndex       = InMesh.Indices[TriangleIndex * 3ULL + 2ULL];
            const Maths::FVec3f Geometric = ( InMesh.Positions[SecondIndex] - InMesh.Positions[FirstIndex] )
                                                .Cross( InMesh.Positions[ThirdIndex] - InMesh.Positions[FirstIndex] );
            if ( not( Geometric.Dot( InMesh.Normals[FirstIndex] ) > 0.0F ) )
            {
                return false;
            }
        }
        return true;
    }

    /** @brief Whether every normal is unit length within tolerance. */
    [[nodiscard]] Bool AllNormalsAreUnit ( const FGeneratedPrimitive &InMesh ) noexcept
    {
        for ( const Maths::FVec3f &Normal : InMesh.Normals )
        {
            if ( Maths::Abs( Normal.Length() - 1.0F ) > 1.0e-4F )
            {
                return false;
            }
        }
        return true;
    }

    /** @brief Whether the span shapes are mutually consistent. */
    [[nodiscard]] Bool IsConsistent ( const FGeneratedPrimitive &InMesh ) noexcept
    {
        return InMesh.Normals.size() == InMesh.Positions.size() and InMesh.Indices.size() % 3ULL == 0ULL and
               not InMesh.Positions.empty();
    }

} // namespace

LUMEN_TEST( PrimitiveFactory, PlaneFacesUp )
{
    const FGeneratedPrimitive Mesh =
        GeneratePrimitive( FPrimitiveDesc{ .Shape = EPrimitiveShape::Plane, .Size = { 40.0F, 0.0F, 40.0F } } );

    LUMEN_CHECK_TRUE( IsConsistent( Mesh ) );
    LUMEN_CHECK_EQ( Mesh.Positions.size(), 4ULL );
    LUMEN_CHECK_TRUE( AllTrianglesFaceOutward( Mesh ) );
    for ( const Maths::FVec3f &Normal : Mesh.Normals )
    {
        LUMEN_CHECK_TRUE( ( Normal == Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ) );
    }
}

LUMEN_TEST( PrimitiveFactory, BoxHasFaceNormals )
{
    const FGeneratedPrimitive Mesh =
        GeneratePrimitive( FPrimitiveDesc{ .Shape = EPrimitiveShape::Box, .Size = { 2.0F, 3.0F, 4.0F } } );

    LUMEN_CHECK_TRUE( IsConsistent( Mesh ) );
    LUMEN_CHECK_EQ( Mesh.Positions.size(), 24ULL );
    LUMEN_CHECK_EQ( Mesh.Indices.size(), 36ULL );
    LUMEN_CHECK_TRUE( AllNormalsAreUnit( Mesh ) );
    LUMEN_CHECK_TRUE( AllTrianglesFaceOutward( Mesh ) );

    /* Vertices lie on the authored half extents, centred on the origin. */
    for ( const Maths::FVec3f &Position : Mesh.Positions )
    {
        LUMEN_CHECK_TRUE( Maths::Abs( Position.X ) <= 1.0F and Maths::Abs( Position.Y ) <= 1.5F and
                          Maths::Abs( Position.Z ) <= 2.0F );
    }
}

LUMEN_TEST( PrimitiveFactory, SphereNormalsAreRadial )
{
    const FGeneratedPrimitive Mesh =
        GeneratePrimitive( FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { 1.0F, 1.0F, 1.0F } } );

    LUMEN_CHECK_TRUE( IsConsistent( Mesh ) );
    LUMEN_CHECK_TRUE( AllNormalsAreUnit( Mesh ) );
    LUMEN_CHECK_TRUE( AllTrianglesFaceOutward( Mesh ) );

    /* Unit sphere: each smoothed normal coincides with its vertex direction. */
    for ( USize Index = 0ULL; Index < Mesh.Positions.size(); ++Index )
    {
        const Maths::FVec3f Direction = Mesh.Positions[Index].NormalizeOr( Maths::FVec3f{ 0.0F, 1.0F, 0.0F } );
        LUMEN_CHECK_TRUE( Mesh.Normals[Index].Dot( Direction ) > 0.999F );
    }

    /* Ellipsoid variant: still unit, smoother, extents authored. */
    const FGeneratedPrimitive Ellipsoid =
        GeneratePrimitive( FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { 2.0F, 1.0F, 1.0F } } );
    LUMEN_CHECK_TRUE( AllNormalsAreUnit( Ellipsoid ) );
    LUMEN_CHECK_TRUE( AllTrianglesFaceOutward( Ellipsoid ) );
    Float32 MaxAbsX = 0.0F;
    Float32 MaxAbsY = 0.0F;
    for ( const Maths::FVec3f &Position : Ellipsoid.Positions )
    {
        MaxAbsX = Maths::Max( MaxAbsX, Maths::Abs( Position.X ) );
        MaxAbsY = Maths::Max( MaxAbsY, Maths::Abs( Position.Y ) );
    }
    LUMEN_CHECK_TRUE( Maths::Abs( MaxAbsX - 1.0F ) < 1.0e-5F );
    LUMEN_CHECK_TRUE( Maths::Abs( MaxAbsY - 0.5F ) < 1.0e-5F );
}

LUMEN_TEST( PrimitiveFactory, CylinderSidesSmoothCapsFlat )
{
    const FGeneratedPrimitive Mesh =
        GeneratePrimitive( FPrimitiveDesc{ .Shape = EPrimitiveShape::Cylinder, .Size = { 2.0F, 3.0F, 2.0F } } );

    LUMEN_CHECK_TRUE( IsConsistent( Mesh ) );
    LUMEN_CHECK_TRUE( AllNormalsAreUnit( Mesh ) );
    LUMEN_CHECK_TRUE( AllTrianglesFaceOutward( Mesh ) );

    /* Cap normals are exactly +/-Y and sit at the authored half height. */
    Bool bSawTopCap    = false;
    Bool bSawBottomCap = false;
    for ( USize Index = 0ULL; Index < Mesh.Positions.size(); ++Index )
    {
        const Maths::FVec3f &Normal = Mesh.Normals[Index];
        if ( Normal == Maths::FVec3f{ 0.0F, 1.0F, 0.0F } )
        {
            bSawTopCap = true;
            LUMEN_CHECK_TRUE( Maths::Abs( Mesh.Positions[Index].Y - 1.5F ) < 1.0e-6F );
        }
        else if ( Normal == Maths::FVec3f{ 0.0F, -1.0F, 0.0F } )
        {
            bSawBottomCap = true;
            LUMEN_CHECK_TRUE( Maths::Abs( Mesh.Positions[Index].Y + 1.5F ) < 1.0e-6F );
        }
    }
    LUMEN_CHECK_TRUE( bSawTopCap );
    LUMEN_CHECK_TRUE( bSawBottomCap );
}

} // namespace Lumen
