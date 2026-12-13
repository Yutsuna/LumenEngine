/**
 * @file EnginePrimitiveFactory.cpp
 * @brief Centred plane, box, sphere and cylinder meshes with smoothed normals.
 */

#include <Engine/Modules/EnginePrimitiveFactory.hpp>

#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

/** @brief Tessellation of the round primitives (segments around, rings along). */
constexpr Lumen::UInt32 RoundSegments = 32U;
constexpr Lumen::UInt32 SphereRings   = 16U;

/* */

/** @brief Appends one XY-planar quad strip fragment: the shared two-triangle pattern. */
void AppendQuad ( Lumen::TVector<Lumen::UInt32> &InOutIndices,
                  const Lumen::UInt32 InFirst,
                  const Lumen::UInt32 InSecond,
                  const Lumen::UInt32 InThird,
                  const Lumen::UInt32 InFourth ) noexcept
{
    InOutIndices.push_back( InFirst );
    InOutIndices.push_back( InSecond );
    InOutIndices.push_back( InThird );
    InOutIndices.push_back( InFirst );
    InOutIndices.push_back( InThird );
    InOutIndices.push_back( InFourth );
}

/* */

/** @brief Generates the XZ plane at the origin (normals +Y); Size.Y is ignored. */
void GeneratePlane ( const Lumen::Maths::FVec3f &InSize, Lumen::Runtime::Internal::FGeneratedPrimitive &InOutMesh ) noexcept
{
    using namespace Lumen;

    const Float32 HalfX = InSize.X * 0.5F;
    const Float32 HalfZ = InSize.Z * 0.5F;
    InOutMesh.Positions = {
        Maths::FVec3f{ -HalfX, 0.0F, -HalfZ },
        Maths::FVec3f{ -HalfX, 0.0F, HalfZ },
        Maths::FVec3f{ HalfX, 0.0F, HalfZ },
        Maths::FVec3f{ HalfX, 0.0F, -HalfZ },
    };
    InOutMesh.Normals = TVector<Maths::FVec3f>( 4ULL, Maths::FVec3f{ 0.0F, 1.0F, 0.0F } );
    InOutMesh.Indices = { 0U, 1U, 2U, 0U, 2U, 3U };
}

/* */

/** @brief Generates the 24-vertex face-normal box centred on the origin. */
void GenerateBox ( const Lumen::Maths::FVec3f &InSize, Lumen::Runtime::Internal::FGeneratedPrimitive &InOutMesh ) noexcept
{
    using namespace Lumen;

    /** @struct FBoxFace -- one face basis (Normal, TangentU, TangentV with U x V = Normal). */
    struct FBoxFace final
    {
        Maths::FVec3f Normal;
        Maths::FVec3f TangentU;
        Maths::FVec3f TangentV;
    };

    constexpr FBoxFace Faces[] = {
        { Maths::FVec3f{ 1.0F, 0.0F, 0.0F }, Maths::FVec3f{ 0.0F, 1.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, 1.0F } },
        { Maths::FVec3f{ -1.0F, 0.0F, 0.0F }, Maths::FVec3f{ 0.0F, 1.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, -1.0F } },
        { Maths::FVec3f{ 0.0F, 1.0F, 0.0F }, Maths::FVec3f{ 1.0F, 0.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, -1.0F } },
        { Maths::FVec3f{ 0.0F, -1.0F, 0.0F }, Maths::FVec3f{ 1.0F, 0.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, 1.0F } },
        { Maths::FVec3f{ 0.0F, 0.0F, 1.0F }, Maths::FVec3f{ 1.0F, 0.0F, 0.0F }, Maths::FVec3f{ 0.0F, 1.0F, 0.0F } },
        { Maths::FVec3f{ 0.0F, 0.0F, -1.0F }, Maths::FVec3f{ 1.0F, 0.0F, 0.0F }, Maths::FVec3f{ 0.0F, -1.0F, 0.0F } },
    };

    const Maths::FVec3f Half            = InSize * 0.5F;
    constexpr Float32 CornerSigns[4][2] = { { -1.0F, -1.0F }, { 1.0F, -1.0F }, { 1.0F, 1.0F }, { -1.0F, 1.0F } };

    for ( const FBoxFace &Face : Faces )
    {
        const Float32 NormalExtent   = Maths::Abs( Face.Normal.Dot( Half ) );
        const Float32 TangentUExtent = Maths::Abs( Face.TangentU.Dot( Half ) );
        const Float32 TangentVExtent = Maths::Abs( Face.TangentV.Dot( Half ) );
        const UInt32 BaseIndex       = static_cast<UInt32>( InOutMesh.Positions.size() );

        for ( const auto &Signs : CornerSigns )
        {
            const Maths::FVec3f Corner = Face.Normal * NormalExtent + Face.TangentU * ( Signs[0] * TangentUExtent ) +
                                         Face.TangentV * ( Signs[1] * TangentVExtent );
            InOutMesh.Positions.push_back( Corner );
            InOutMesh.Normals.push_back( Face.Normal );
        }
        AppendQuad( InOutMesh.Indices, BaseIndex, BaseIndex + 1U, BaseIndex + 2U, BaseIndex + 3U );
    }
}

/* */

/** @brief Generates the smoothed ellipsoid centred on the origin (pole fans, seam duplicated). */
void GenerateSphere ( const Lumen::Maths::FVec3f &InSize, Lumen::Runtime::Internal::FGeneratedPrimitive &InOutMesh ) noexcept
{
    using namespace Lumen;

    const Maths::FVec3f Radii{ InSize.X * 0.5F, InSize.Y * 0.5F, InSize.Z * 0.5F };
    const UInt32 Columns = RoundSegments + 1U;

    /* Pole fans instead of degenerate pole quads: single apex vertices, no zero-area triangles. */
    const UInt32 TopPoleIndex = 0U;
    InOutMesh.Positions.push_back( Maths::FVec3f{ 0.0F, Radii.Y, 0.0F } );
    InOutMesh.Normals.push_back( Maths::FVec3f{ 0.0F, 1.0F, 0.0F } );

    for ( UInt32 Ring = 1U; Ring < SphereRings; ++Ring )
    {
        const Float64 Phi    = Maths::Pi<Float64> * static_cast<Float64>( Ring ) / static_cast<Float64>( SphereRings );
        const Float64 SinPhi = Maths::Sin( Phi );
        const Float64 CosPhi = Maths::Cos( Phi );

        for ( UInt32 Segment = 0U; Segment <= RoundSegments; ++Segment )
        {
            const Float64 Theta = Maths::TwoPi<Float64> * static_cast<Float64>( Segment ) / static_cast<Float64>( RoundSegments );
            const Float64 SinTheta = Maths::Sin( Theta );
            const Float64 CosTheta = Maths::Cos( Theta );

            const Maths::FVec3f Direction{ static_cast<Float32>( SinPhi * CosTheta ), static_cast<Float32>( CosPhi ),
                                           static_cast<Float32>( SinPhi * SinTheta ) };
            InOutMesh.Positions.push_back( Maths::FVec3f{ Direction.X * Radii.X, Direction.Y * Radii.Y, Direction.Z * Radii.Z } );

            /* Ellipsoid gradient normal: (dir.x/rx, dir.y/ry, dir.z/rz), normalized. */
            const Maths::FVec3f Gradient{ Direction.X / Radii.X, Direction.Y / Radii.Y, Direction.Z / Radii.Z };
            InOutMesh.Normals.push_back( Gradient.NormalizeOr( Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ) );
        }
    }

    const UInt32 BottomPoleIndex = static_cast<UInt32>( InOutMesh.Positions.size() );
    InOutMesh.Positions.push_back( Maths::FVec3f{ 0.0F, -Radii.Y, 0.0F } );
    InOutMesh.Normals.push_back( Maths::FVec3f{ 0.0F, -1.0F, 0.0F } );

    /* Ring rows sit after the top pole: row Ring (1-based) starts at 1 + (Ring-1)*Columns. */
    const auto RingBase = [] ( const UInt32 InRing ) noexcept -> UInt32
    {
        return 1U + ( InRing - 1U ) * ( RoundSegments + 1U );
    };

    for ( UInt32 Segment = 0U; Segment < RoundSegments; ++Segment )
    {
        InOutMesh.Indices.push_back( TopPoleIndex );
        InOutMesh.Indices.push_back( RingBase( 1U ) + Segment + 1U );
        InOutMesh.Indices.push_back( RingBase( 1U ) + Segment );
    }

    for ( UInt32 Ring = 1U; Ring + 1U < SphereRings; ++Ring )
    {
        for ( UInt32 Segment = 0U; Segment < RoundSegments; ++Segment )
        {
            const UInt32 First  = RingBase( Ring ) + Segment;
            const UInt32 Second = First + 1U;
            const UInt32 Third  = First + Columns;
            const UInt32 Fourth = Third + 1U;
            /* Perimeter order (theta, theta+1, next ring theta+1, next ring theta): CCW outside. */
            AppendQuad( InOutMesh.Indices, First, Second, Fourth, Third );
        }
    }

    for ( UInt32 Segment = 0U; Segment < RoundSegments; ++Segment )
    {
        InOutMesh.Indices.push_back( BottomPoleIndex );
        InOutMesh.Indices.push_back( RingBase( SphereRings - 1U ) + Segment );
        InOutMesh.Indices.push_back( RingBase( SphereRings - 1U ) + Segment + 1U );
    }
}

/* */

/** @brief Generates the smoothed-side cylinder with flat caps, centred on the origin. */
void GenerateCylinder ( const Lumen::Maths::FVec3f &InSize, Lumen::Runtime::Internal::FGeneratedPrimitive &InOutMesh ) noexcept
{
    using namespace Lumen;

    const Float32 RadiusX    = InSize.X * 0.5F;
    const Float32 RadiusZ    = InSize.Z * 0.5F;
    const Float32 HalfHeight = InSize.Y * 0.5F;
    const UInt32 Columns     = RoundSegments + 1U;

    /* Smooth laterally: bottom row, then top row (both with the seam duplicated). */
    for ( UInt32 Row = 0U; Row < 2U; ++Row )
    {
        const Float32 Y = Row == 0U ? -HalfHeight : HalfHeight;
        for ( UInt32 Segment = 0U; Segment <= RoundSegments; ++Segment )
        {
            const Float64 Theta = Maths::TwoPi<Float64> * static_cast<Float64>( Segment ) / static_cast<Float64>( RoundSegments );
            const Float64 SinTheta = Maths::Sin( Theta );
            const Float64 CosTheta = Maths::Cos( Theta );

            InOutMesh.Positions.push_back(
                Maths::FVec3f{ static_cast<Float32>( CosTheta ) * RadiusX, Y, static_cast<Float32>( SinTheta ) * RadiusZ } );
            const Maths::FVec3f Gradient{ static_cast<Float32>( CosTheta ) / RadiusX, 0.0F,
                                          static_cast<Float32>( SinTheta ) / RadiusZ };
            InOutMesh.Normals.push_back( Gradient.NormalizeOr( Maths::FVec3f{ 1.0F, 0.0F, 0.0F } ) );
        }
    }

    for ( UInt32 Segment = 0U; Segment < RoundSegments; ++Segment )
    {
        const UInt32 BottomFirst  = Segment;
        const UInt32 BottomSecond = Segment + 1U;
        const UInt32 TopFirst     = Columns + Segment;
        const UInt32 TopSecond    = TopFirst + 1U;
        /* Perimeter order (bottom, top, top+1, bottom+1): CCW outside. */
        AppendQuad( InOutMesh.Indices, BottomFirst, TopFirst, TopSecond, BottomSecond );
    }

    /* Caps: centre + duplicated ring per cap, flat +/-Y normals. */
    for ( UInt32 Cap = 0U; Cap < 2U; ++Cap )
    {
        const Bool bTop = Cap == 0U;
        const Float32 Y = bTop ? HalfHeight : -HalfHeight;
        const Maths::FVec3f CapNormal{ 0.0F, bTop ? 1.0F : -1.0F, 0.0F };
        const UInt32 CenterIndex = static_cast<UInt32>( InOutMesh.Positions.size() );
        InOutMesh.Positions.push_back( Maths::FVec3f{ 0.0F, Y, 0.0F } );
        InOutMesh.Normals.push_back( CapNormal );

        const UInt32 RingBase = static_cast<UInt32>( InOutMesh.Positions.size() );
        for ( UInt32 Segment = 0U; Segment <= RoundSegments; ++Segment )
        {
            const Float64 Theta = Maths::TwoPi<Float64> * static_cast<Float64>( Segment ) / static_cast<Float64>( RoundSegments );
            InOutMesh.Positions.push_back( Maths::FVec3f{ static_cast<Float32>( Maths::Cos( Theta ) ) * RadiusX, Y,
                                                          static_cast<Float32>( Maths::Sin( Theta ) ) * RadiusZ } );
            InOutMesh.Normals.push_back( CapNormal );
        }

        for ( UInt32 Segment = 0U; Segment < RoundSegments; ++Segment )
        {
            if ( bTop )
            {
                InOutMesh.Indices.push_back( CenterIndex );
                InOutMesh.Indices.push_back( RingBase + Segment + 1U );
                InOutMesh.Indices.push_back( RingBase + Segment );
            }
            else
            {
                InOutMesh.Indices.push_back( CenterIndex );
                InOutMesh.Indices.push_back( RingBase + Segment );
                InOutMesh.Indices.push_back( RingBase + Segment + 1U );
            }
        }
    }
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::Internal::FGeneratedPrimitive
Lumen::Runtime::Internal::GeneratePrimitive ( const FPrimitiveDesc &InDesc ) noexcept
{
    FGeneratedPrimitive Mesh;
    switch ( InDesc.Shape )
    {
    case EPrimitiveShape::Plane:
        GeneratePlane( InDesc.Size, Mesh );
        break;
    case EPrimitiveShape::Box:
        GenerateBox( InDesc.Size, Mesh );
        break;
    case EPrimitiveShape::Sphere:
        GenerateSphere( InDesc.Size, Mesh );
        break;
    case EPrimitiveShape::Cylinder:
        GenerateCylinder( InDesc.Size, Mesh );
        break;
    default:
        break;
    }
    return Mesh;
}
