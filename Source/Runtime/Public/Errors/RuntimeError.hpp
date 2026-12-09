/**
 * @file RuntimeError.hpp
 * @brief Structured failures produced by Runtime lifecycle stages.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <String/String.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Unexpected.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @enum ERuntimeStage
     * @brief Pipeline stage that produced an error.
     */
    enum class ERuntimeStage : UInt8
    {
        PreInit,
        Init,
        PostInit,
        PreRender,
        Render,
        PostRender,
        PreUpdate,
        Update,
        PostUpdate,
        Shutdown,
    };

    /**
     * @enum ERuntimeErrorCode
     * @brief Stable Runtime failure categories. The numeric value doubles as the process exit code.
     */
    enum class ERuntimeErrorCode : UInt8
    {
        None = 0,
        OutOfMemory,
        Unknown,
        InvalidState,
        ServiceUnavailable,
        WiringError,
        PlatformInitializationFailed,
        WindowCreationFailed,
        InvalidDesc,
    };

    /**
     * @struct FRuntimeError
     * @brief Owns the diagnostic associated with a Runtime failure.
     */
    struct FRuntimeError
    {
        ERuntimeStage Stage    = ERuntimeStage::Init;
        ERuntimeErrorCode Code = ERuntimeErrorCode::Unknown;
        FString Message;

        [[nodiscard]] constexpr Int32 ToExitCode () const noexcept;
    };

    template <class TObjectType> using TRuntimeResult = TExpected<TObjectType, FRuntimeError>;

    [[nodiscard]] inline TUnexpected<FRuntimeError>
    RuntimeFailure ( const ERuntimeStage InStage, const ERuntimeErrorCode InCode, FString InMessage ) noexcept;

} // namespace Runtime

} // namespace Lumen

#include "Inline/RuntimeError.inl"
