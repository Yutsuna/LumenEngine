/**
 * @file DebugCustomStats.hpp
 * @brief The numbers modules and mods publish next to the statistics of the engine.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/Registry/OwnedRegistry.hpp>

#include <Errors/RuntimeError.hpp>

#include <Script/ScriptValue.hpp>

#include <Services/DebugService.hpp>

#include <String/StringView.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @class FDebugCustomStats
         * @brief Numbers held for their owners, read as one document: owner, then name.
         */
        class FDebugCustomStats final
        {
        public:

            /** @brief Creates or replaces a number of InOwner. A refused one changes nothing. */
            [[nodiscard]] TRuntimeResult<void> Set ( FStringView InOwner, const FDebugCustomStat &InStat ) noexcept;

            void ReleaseOwner ( FStringView InOwner ) noexcept;

            /** @brief Nested as dotted names are read: the owner "Mod.Boss" is an object of the object "Mod". */
            [[nodiscard]] Script::FValue MakeDocument () noexcept;

        private:

            /** @brief Whether a new statistic fits: there is room, and InPath crosses none that exists. */
            [[nodiscard]] TRuntimeResult<void> RequireRoom ( FStringView InPath ) noexcept;

        private:

            TOwnedRegistry<Script::FValue> Stats; /**< By dotted path, owner included. */
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
