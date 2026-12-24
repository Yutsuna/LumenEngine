/**
 * @file RenderPipelineState.hpp
 * @brief Backend-neutral formats and fixed-function state of a graphics pipeline.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/EnumFlags.hpp>

namespace Lumen
{

/**
 * @enum ERenderFormat
 * @brief Backend-neutral pixel and vertex formats.
 * @details The depth formats describe depth attachments only: they are neither a color format nor a vertex format.
 */
enum class ERenderFormat : UInt8
{
    Unknown,
    R8Unorm,
    RGBA8Unorm,
    RGBA16Float,
    RG32Float,
    RGBA32Float,
    RGB32Float,
    D16Unorm,
    D32Float,
};

/**
 * @enum ERenderPrimitiveTopology
 * @brief How the vertices of a draw assemble into primitives.
 */
enum class ERenderPrimitiveTopology : UInt8
{
    PointList,
    LineList,
    LineStrip,
    TriangleList,
    TriangleStrip,
};

/**
 * @enum ERenderFillMode
 * @brief What is drawn of a triangle: its surface, its edges or its corners.
 */
enum class ERenderFillMode : UInt8
{
    Solid,
    Wireframe,
    Point,
};

/**
 * @enum ERenderCullMode
 * @brief Triangles dropped before they are drawn, by the side they show.
 */
enum class ERenderCullMode : UInt8
{
    None,
    Front,
    Back,
};

/**
 * @enum ERenderFrontFace
 * @brief Winding of the triangles seen from their front, as they appear on the screen.
 */
enum class ERenderFrontFace : UInt8
{
    CounterClockwise,
    Clockwise,
};

/**
 * @enum ERenderCompareFunction
 * @brief Test a new value must pass against the stored one: Less keeps the values smaller than what is stored.
 */
enum class ERenderCompareFunction : UInt8
{
    Never,
    Less,
    Equal,
    LessEqual,
    Greater,
    NotEqual,
    GreaterEqual,
    Always,
};

/**
 * @enum ERenderBlendFactor
 * @brief Weight of a blended color: the source is what the pixel shader writes, the destination what the target holds.
 */
enum class ERenderBlendFactor : UInt8
{
    Zero,
    One,
    SourceAlpha,
    InverseSourceAlpha,
    DestinationColor,
    InverseDestinationColor,
};

/**
 * @enum ERenderBlendOp
 * @brief How the weighted source and destination combine. Min and Max ignore the weights.
 */
enum class ERenderBlendOp : UInt8
{
    Add,
    Subtract,        /**< Source minus destination. */
    ReverseSubtract, /**< Destination minus source. */
    Min,
    Max,
};

/**
 * @enum ERenderColorWrite
 * @brief Channels a draw may change in its color target (bitmask).
 */
enum class ERenderColorWrite : UInt8
{
    None  = 0U,
    Red   = 1U << 0U,
    Green = 1U << 1U,
    Blue  = 1U << 2U,
    Alpha = 1U << 3U,
    All   = Red | Green | Blue | Alpha,
};

LUMEN_ENUM_FLAGS( ERenderColorWrite )

/**
 * @enum ERenderVertexInputRate
 * @brief When a vertex attribute moves to its next value: at each vertex, or at each instance.
 */
enum class ERenderVertexInputRate : UInt8
{
    Vertex,
    Instance,
};

/**
 * @struct FRenderRasterizerState
 * @brief How triangles become pixels. The defaults draw both sides of every triangle, filled.
 */
struct FRenderRasterizerState final
{
    ERenderFillMode Fill       = ERenderFillMode::Solid;
    ERenderCullMode Cull       = ERenderCullMode::None;
    ERenderFrontFace FrontFace = ERenderFrontFace::CounterClockwise;

    /** @brief Cuts the geometry nearer than the near plane or beyond the far plane; false flattens it onto the plane. */
    Bool bDepthClip = true;

    /** @brief Added to the depth of a triangle, in smallest steps of its format: positive moves a reversed depth nearer. */
    Float32 DepthBiasConstant = 0.0F;

    /** @brief Same, multiplied by the depth slope of the triangle. */
    Float32 DepthBiasSlope = 0.0F;
};

/**
 * @struct FRenderDepthState
 * @brief The depth attachment of a pipeline and how its draws use it. The defaults expect no depth attachment.
 */
struct FRenderDepthState final
{
    /** @brief Format of the depth attachment of the pass; Unknown when the pass has none. */
    ERenderFormat Format = ERenderFormat::Unknown;

    /** @brief Drops the pixels that fail Compare. Needs a Format. */
    Bool bTest = false;

    /** @brief Stores the depth of the pixels kept. Needs bTest: Compare = Always stores every one of them. */
    Bool bWrite = false;

    /** @brief The default keeps the nearest surface of a reversed depth (see SceneDepthState). */
    ERenderCompareFunction Compare = ERenderCompareFunction::GreaterEqual;
};

/**
 * @struct FRenderBlendState
 * @brief How the output of the pixel shader combines with a color target. The defaults replace what the target holds.
 */
struct FRenderBlendState final
{
    Bool bEnabled                       = false;
    ERenderBlendFactor SourceColor      = ERenderBlendFactor::One;
    ERenderBlendFactor DestinationColor = ERenderBlendFactor::Zero;
    ERenderBlendOp ColorOp              = ERenderBlendOp::Add;
    ERenderBlendFactor SourceAlpha      = ERenderBlendFactor::One;
    ERenderBlendFactor DestinationAlpha = ERenderBlendFactor::Zero;
    ERenderBlendOp AlphaOp              = ERenderBlendOp::Add;

    /** @brief Applies with and without blending. */
    ERenderColorWrite WriteMask = ERenderColorWrite::All;

    /** @brief Draws over the target by coverage, for colors already multiplied by their alpha. */
    [[nodiscard]] static constexpr FRenderBlendState PremultipliedAlpha () noexcept;

    /** @brief Adds to the target. */
    [[nodiscard]] static constexpr FRenderBlendState Additive () noexcept;

    /** @brief Whether both states blend and write the exact same way. */
    [[nodiscard]] constexpr Bool operator==( const FRenderBlendState &InOther ) const noexcept = default;
};

} // namespace Lumen

#include "Inline/RenderPipelineState.inl"
