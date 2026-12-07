/**
 * @file FilesystemUtils.cpp
 * @brief Implements search-path resolution helpers.
 */

#include <Filesystem/FilesystemUtils.hpp>

/**
 * Public
 */

Lumen::TOptional<Lumen::Filesystem::FPath>
Lumen::Filesystem::ResolveExistingPath ( const IFileSystem &InFileSystem,
                                         const FStringView InName,
                                         const FStringView InParent,
                                         const TSpan<const FString> InSearchRoots ) noexcept
{
    const FPath NamePath( InName );
    if ( NamePath.IsAbsolute() )
    {
        return InFileSystem.FileExists( NamePath ) ? TOptional<FPath>( NamePath ) : TOptional<FPath>();
    }

    /**
     * INFO: Ensures the path is resolved relative to the parent directory, if provided.
     */

    if ( not InParent.empty() )
    {
        const FPath Candidate = FPath( InParent ).GetParent() / InName;
        if ( InFileSystem.FileExists( Candidate ) )
        {
            return TOptional<FPath>( Candidate );
        }
    }

    /**
     * INFO: Resolves the path relative to the search roots, if provided.
     */

    for ( const FString &Root : InSearchRoots )
    {
        const FPath Candidate = FPath( Root ) / InName;
        if ( InFileSystem.FileExists( Candidate ) )
        {
            return TOptional<FPath>( Candidate );
        }
    }

    return InFileSystem.FileExists( NamePath ) ? TOptional<FPath>( NamePath ) : TOptional<FPath>();
}

/* */

Lumen::TOptional<Lumen::Filesystem::FPath> Lumen::Filesystem::ResolveExistingPath (
    const IFileSystem &InFileSystem, const FStringView InName, const TSpan<const FString> InSearchRoots ) noexcept
{
    return ResolveExistingPath( InFileSystem, InName, FStringView(), InSearchRoots );
}
