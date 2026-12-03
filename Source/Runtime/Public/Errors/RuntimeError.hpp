/**
 * @file RuntimeError.hpp
 * @brief Lumen Engine Runtime Errors
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Unexpected.hpp>

#include <String/StringView.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @enum ERuntimeStage
     * @brief Pipeline Stages that produced an error.
     */
    enum class ERuntimeStage : UInt8
    {
        PreInit,
        Init,
        PostInit,
        /* */
        PreRender,
        Render,
        PostRender,
        /* */
        PreUpdate,
        Update,
        PostUpdate,
        /* */
        Shutdown,
    };

    /**
     * @enum ERuntimeErrorCode
     * @brief Stable error codes. The numeric value doubles as the process exit code.
     */
    enum class ERuntimeErrorCode : UInt8
    {
        None = 0,
        OutOfMemory,
        Unknown,
    };

    /**
     * @struct FRuntimeError
     * @brief Represents a Runtime Error.
     */
    struct FRuntimeError
    {
        ERuntimeStage Stage;
        ERuntimeErrorCode Code;
        FStringView Message;

        [[nodiscard]] constexpr Int32 ToExitCode () const noexcept;
    };

    /** @brief Result type of every Runtime stage. */
    template <class TObjectType> using TRuntimeResult = TExpected<TObjectType, FRuntimeError>;

    [[nodiscard]] constexpr TUnexpected<FRuntimeError>
    RuntimeFailure ( const ERuntimeStage InStage, const ERuntimeErrorCode InCode, const FStringView InMessage ) noexcept;

} // namespace Runtime

} // namespace Lumen

#include "Inline/RuntimeError.inl"
