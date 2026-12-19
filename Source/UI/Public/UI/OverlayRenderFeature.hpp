/**
 * @file OverlayRenderFeature.hpp
 * @brief The render feature drawing the latest overlay frame over the finished image.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>

#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <Thread/TripleBuffer.hpp>

#include <UI/FontAtlas.hpp>
#include <UI/OverlayFrame.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @struct FOverlayFrameConstants
     * @brief Inline constants of the overlay pipeline (the `LumenOverlay` block of the overlay program).
     */
    struct FOverlayFrameConstants final
    {
        Float32 ScaleX  = 0.0F;
        Float32 ScaleY  = 0.0F;
        Float32 OffsetX = 0.0F;
        Float32 OffsetY = 0.0F;
    };

    static_assert( sizeof( FOverlayFrameConstants ) == 16U, "The overlay inline-constant block is two std140 vec2" );

    /**
     * @struct FOverlayRenderPacket
     * @brief A physical frame and the exact atlas generation its glyph UVs reference.
     */
    struct FOverlayRenderPacket final
    {
        FRenderOverlayFrame Frame;
        TSharedPtr<const FFontAtlas> Atlas;
        UInt64 FontGeneration = 0ULL;
    };

    /**
     * @class FOverlayRenderFeature
     * @brief A post feature: draws the newest frame published in its triple buffer with premultiplied blending.
     * @details Created by the overlay provider and registered through `Renderer.AddPostFeature`, so it runs after
     *          the technique's own rendering and never enters any accumulation history. The producer writes frames
     *          from the game thread; Record reads the latest one on the render thread and keeps drawing it until
     *          a newer frame is published. An empty frame records nothing.
     */
    class FOverlayRenderFeature final : public IRenderFeature
    {
    public:

        using FFrameBuffer = Thread::TTripleBuffer<FOverlayRenderPacket>;

        /**
         * @brief Compiles the packaged overlay program, found under the executable directory.
         * @details The program is a scan of the overlay's program directory: its inline-constant block is checked
         *          against FOverlayFrameConstants, so a drifting shader fails here and not at the first draw.
         */
        [[nodiscard]] static FShaderSetResult LoadShaders () noexcept;

        /**
         * @brief Binds the shader set, atlas and frame mailbox the feature draws from.
         * @param InShaders Compiled overlay program (vertex then pixel stage).
         * @param InAtlas Initial physical atlas; a packet of another generation replaces its GPU resources.
         * @param InFrames Mailbox written by the producer; the feature is its only reader.
         */
        FOverlayRenderFeature ( TSharedPtr<const FRenderShaderSet> InShaders,
                                TSharedPtr<const FFontAtlas> InAtlas,
                                TSharedPtr<FFrameBuffer> InFrames,
                                UInt64 InAtlasGeneration = 0ULL ) noexcept;

        [[nodiscard]] FRenderExtensionExpected Initialize ( IRenderFeatureHost &InHost,
                                                            const FRenderExtent3D &InExtent ) noexcept override;
        [[nodiscard]] FRenderExtensionExpected Record ( const FRenderFrameExtensionContext &InContext ) noexcept override;

    private:

        /** @brief Uploads and binds a new physical atlas without replacing the overlay pipeline. */
        [[nodiscard]] FRenderExtensionExpected RebuildAtlas ( IRenderFeatureHost &InHost,
                                                              const TSharedPtr<const FFontAtlas> &InAtlas ) noexcept;

        /** @brief Makes the dynamic buffers at least as large as the frame needs (doubling, never shrinking). */
        [[nodiscard]] FRenderExtensionExpected EnsureCapacity ( IRenderFeatureHost &InHost,
                                                                const FRenderOverlayFrame &InFrame ) noexcept;

        TSharedPtr<const FRenderShaderSet> Shaders;
        TSharedPtr<const FFontAtlas> Atlas;
        TSharedPtr<FFrameBuffer> Frames;

        FRenderPipelineRef Pipeline;
        FRenderSamplerRef Sampler;
        FRenderBindingLayoutRef BindingLayout;
        FRenderBindingSetRef AtlasBindings;
        FRenderBufferRef VertexBuffer;
        FRenderBufferRef IndexBuffer;
        USize VertexCapacity   = 0ULL;
        USize IndexCapacity    = 0ULL;
        UInt64 AtlasGeneration = 0ULL;
    };

} // namespace UI

} // namespace Lumen
