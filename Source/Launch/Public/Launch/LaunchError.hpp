/**
 * @file LaunchError.hpp
 * @brief Common Launch Errors.
 */

#pragma once

#include <LaunchExport.hpp>

#include <Core/CoreTypes.hpp>
#include <Logging/LoggingCategory.hpp>

#include <String/String.hpp>
#include <Templates/Expected.hpp>

namespace Lumen
{

namespace Launch
{

    /**
     * @enum ELaunchErrorCode
     * @brief The numeric value doubles as the process exit code.
     */
    enum class ELaunchErrorCode : UInt8
    {
        None = 0,
        MissingArgument,
        InvalidArgument,
        InvalidConfiguration,
        ConfigParseFailed,
        OutOfMemory,
        HelpRequested,
        Unknown,
    };

    /**
     * @struct FLaunchError
     * @brief Launch Error Data type.
     */
    struct FLaunchError
    {
        ELaunchErrorCode Code;
        FString Message;

        [[nodiscard]] constexpr Int32 ToExitCode () const noexcept;
    };

    /** @brief Result type of every launch stage. */
    template <class TObjectType> using TLaunchResult = TExpected<TObjectType, FLaunchError>;

    /** @brief Builds the failure side of a TLaunchResult. */
    [[nodiscard]] inline TUnexpected<FLaunchError> LaunchFailure ( const ELaunchErrorCode InCode, FString InMessage ) noexcept;

    extern const LAUNCH_EXPORT FLogCategory LaunchLog;

} // namespace Launch

} // namespace Lumen

#include "Inline/LaunchError.inl"
