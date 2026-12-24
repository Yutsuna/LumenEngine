/**
 * @file OpenGLRenderFixture.inl
 * @brief Implements the templates of the pixel test fixture.
 */

#pragma once

#include "../OpenGLRenderFixture.hpp"

#include <Tests/UnitTest.hpp>

#include <utility>

/**
 * Public
 */

template <typename TValue> TValue Lumen::RHIOpenGL::Tests::Require ( TExpected<TValue, RHI::FRHIError> InResult )
{
    LUMEN_CHECK_MSG( InResult.HasValue(), InResult.HasValue() ? FString{} : InResult.Error().Message );
    return *std::move( InResult );
}

/* */

template <typename TValue>
Lumen::TSpan<const Lumen::Byte> Lumen::RHIOpenGL::Tests::AsBytes ( const TSpan<const TValue> InValues ) noexcept
{
    return { reinterpret_cast<const Byte *>( InValues.data() ), InValues.size_bytes() };
}
