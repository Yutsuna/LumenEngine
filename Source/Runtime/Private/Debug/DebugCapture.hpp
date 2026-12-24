/**
 * @file DebugCapture.hpp
 * @brief Statistics recorded for a while, then summed up in one JSON file. Reads no clock and no statistic itself.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Filesystem/FileTypes.hpp>
#include <Filesystem/Path.hpp>

#include <Script/ScriptError.hpp>
#include <Script/ScriptValue.hpp>

#include <Services/DebugService.hpp>

#include <String/String.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FDebugCaptureReport
         * @brief The file of a capture.
         */
        struct FDebugCaptureReport final
        {
            FString Name;
            Float64 Period = 0.0;
            TVector<Float64> Seconds;                              /**< When each sample was taken, since the start. */
            Script::FValue Series  = Script::FValue::MakeObject(); /**< By name, one value per sample; Null when it had none. */
            Script::FValue Summary = Script::FValue::MakeObject(); /**< By name, the Maths::FSampleStatistics of its numbers. */
        };

        /**
         * @class FDebugCapture
         * @brief One capture, from an accepted request to its file.
         */
        class FDebugCapture final
        {
        public:

            /**
             * @brief Checks InRequest, then writes the file without a sample: a capture nobody could save does not start.
             * @param InDefaultPeriod Taken when the request has no period.
             * @param InDirectory Created when missing. The name of the capture cannot lead out of it.
             */
            [[nodiscard]] static Script::TScriptResult<FDebugCapture> Start ( const FDebugCaptureRequest &InRequest,
                                                                              Float64 InDefaultPeriod,
                                                                              const Filesystem::FPath &InDirectory ) noexcept;

            /**
             * @brief Adds one sample.
             * @param InSeconds Since the start of the capture.
             * @param InFound From names to values. They may differ between samples: a name is Null where it is missing.
             */
            void Append ( Float64 InSeconds, const Script::FValue &InFound ) noexcept;

            /** @brief Whether the last sample reached the duration asked for. */
            [[nodiscard]] Bool IsOver () const noexcept;

            /** @brief Sums up and writes the file. A failure is logged: the result has no file then, but its summary. */
            [[nodiscard]] FDebugCaptureResult Finish () noexcept;

            [[nodiscard]] Float64 GetPeriod () const noexcept;
            [[nodiscard]] const FString &GetName () const noexcept;
            [[nodiscard]] const FString &GetFile () const noexcept;
            /** @brief The patterns of the statistics to record. */
            [[nodiscard]] const TVector<FString> &GetPatterns () const noexcept;

        private:

            FDebugCapture ( const FDebugCaptureRequest &InRequest,
                            Float64 InPeriod,
                            const Filesystem::FPath &InDirectory ) noexcept;

            [[nodiscard]] TExpected<void, Filesystem::EFileError> Write () const noexcept;

        private:

            Filesystem::FPath File;
            TVector<FString> Patterns;
            Float64 Duration = 0.0;
            FDebugCaptureReport Report;
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
