/**
 * @file OpenGLRenderFixture.hpp
 * @brief Declares the device, targets and submissions shared by the pixel tests of the OpenGL backend.
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>

#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Pipelines/IRHIPipelineLayout.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Resources/RHIResourceUsage.hpp>
#include <RHI/Shaders/IRHIShader.hpp>
#include <RHI/Types/RHIClearValue.hpp>
#include <RHI/Types/RHIFormat.hpp>
#include <RHI/Types/RHISampleCount.hpp>

#include <String/StringView.hpp>
#include <Templates/Function.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHIOpenGL
{

    namespace Tests
    {

        /**
         * @struct FRenderTarget
         * @brief A texture and the view that attaches all of it.
         */
        struct FRenderTarget final
        {
            TSharedRef<RHI::IRHITexture> Texture;
            TSharedRef<RHI::IRHITextureView> View;
        };

        /**
         * @class FOpenGLRenderFixture
         * @brief One GL device on which a test records, submits and reads square targets back.
         * @details Every failure throws the assertion of the test framework.
         */
        class FOpenGLRenderFixture final
        {
        public:

            /** @brief Creates the device; every target of the fixture is InTargetSize pixels wide and high. */
            explicit FOpenGLRenderFixture ( UInt32 InTargetSize );

        public:

            [[nodiscard]] RHI::IRHIDevice &GetDevice () const noexcept;

            [[nodiscard]] TSharedRef<RHI::IRHIShader> MakeShader ( RHI::ERHIShaderStage InStage, FStringView InSource ) const;

            /** @return A color or a depth-stencil target, as InFormat says; a color one can be sampled and copied. */
            [[nodiscard]] FRenderTarget MakeTarget ( RHI::ERHIFormat InFormat,
                                                     RHI::ERHISampleCount InSamples = RHI::ERHISampleCount::Count1 ) const;

            /** @return A device-local buffer that already holds InContents. */
            [[nodiscard]] TSharedRef<RHI::IRHIBuffer> MakeBuffer ( TSpan<const Byte> InContents,
                                                                   RHI::ERHIResourceUsage InUsage ) const;

            /** @return A rendering over the whole of InColors, each cleared to InClear when one is given. */
            [[nodiscard]] RHI::FRHIRenderingDesc MakeRendering ( TSpan<const FRenderTarget> InColors,
                                                                 const RHI::FRHIColorClearValue *InClear ) const;

            /** @brief Records one command list, submits it and waits for the GPU. */
            void Submit ( const TFunction<void( RHI::IRHICommandList & )> &InRecord ) const;

            /** @return The texels of an RGBA8 target, four bytes each, from the lowest clip-space row up. */
            [[nodiscard]] TVector<Byte> Read ( const FRenderTarget &InTarget ) const;

            /** @return The first InSize bytes of a buffer that can be copied. */
            [[nodiscard]] TVector<Byte> Read ( const TSharedRef<RHI::IRHIBuffer> &InBuffer, UInt64 InSize ) const;

        private:

            /** @return The bytes InRecordCopy writes into a readback buffer of InSize bytes. */
            [[nodiscard]] TVector<Byte>
            ReadBack ( UInt64 InSize,
                       const TFunction<void( RHI::IRHICommandList &, const TSharedRef<RHI::IRHIBuffer> & )> &InRecordCopy ) const;

        private:

            TSharedRef<RHI::IRHIDevice> Device;
            TSharedRef<RHI::IRHIQueue> Queue;
            UInt32 TargetSize = 0U;
        };

        /** @return The value of InResult, or the failure of the test with the message of the RHI. */
        template <typename TValue> [[nodiscard]] TValue Require ( TExpected<TValue, RHI::FRHIError> InResult );

        /** @return The bytes of InValues. */
        template <typename TValue> [[nodiscard]] TSpan<const Byte> AsBytes ( TSpan<const TValue> InValues ) noexcept;

    } // namespace Tests

} // namespace RHIOpenGL

} // namespace Lumen

#include "Inline/OpenGLRenderFixture.inl"
