/**
 * @file ModInstance.hpp
 * @brief The state one load of a mod shares between its engine module and the mod manager.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <Scripting/ModDescriptor.hpp>
#include <Scripting/ScriptApi.hpp>
#include <Scripting/ScriptLanguage.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FModInstance
     * @brief One load of one mod. A reload makes a new instance: nothing survives it.
     * @details The module creates the context when it starts and destroys it when it stops; the manager reads it to run
     *          console chunks and to grant permissions. Game thread only.
     */
    class FModInstance final : public FNonCopyable
    {
    public:

        FModInstance ( FModDescriptor InDescriptor,
                       Filesystem::FPath InDirectory,
                       Filesystem::IFileSystem &InFileSystem,
                       IScriptLanguage &InLanguage,
                       TSharedRef<FScriptApi> InApi,
                       FScriptContextDesc InContextDesc ) noexcept;

    public:

        const FModDescriptor Descriptor;
        const Filesystem::FPath Directory;
        Filesystem::IFileSystem &FileSystem;
        IScriptLanguage &Language; /**< Borrowed: its plugin outlives every attached module. */
        const TSharedRef<FScriptApi> Api;
        const FScriptContextDesc ContextDesc;

        TUniquePtr<IScriptContext> Context; /**< Null until the module has started and after it has stopped. */
        Bool bCancelled      = false;       /**< Unloaded or superseded before its queued attach started. */
        Bool bUpdateDisabled = false;       /**< `OnUpdate` raised: it stays silent until the mod is reloaded. */
    };

} // namespace Scripting

} // namespace Lumen
