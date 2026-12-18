/**
 * @file ModInstance.cpp
 * @brief The state one load of a mod shares between its engine module and the mod manager.
 */

#include <Mods/ModInstance.hpp>

/**
 * Public
 */

Lumen::Scripting::FModInstance::FModInstance ( FModDescriptor InDescriptor,
                                               Filesystem::FPath InDirectory,
                                               Filesystem::IFileSystem &InFileSystem,
                                               IScriptLanguage &InLanguage,
                                               TSharedRef<FScriptApi> InApi,
                                               FScriptContextDesc InContextDesc ) noexcept
    : Descriptor( std::move( InDescriptor ) ), Directory( std::move( InDirectory ) ), FileSystem( InFileSystem ),
      Language( InLanguage ), Api( std::move( InApi ) ), ContextDesc( std::move( InContextDesc ) )
{
    /* */
}
