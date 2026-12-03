/**
 * @file FilesystemUtils.cpp
 * @brief Implements search-path resolution helpers.
 */

#include <Filesystem/FilesystemUtils.hpp>

namespace Lumen
{

namespace Filesystem
{

    TOptional<FPath> ResolveExistingPath ( IFileSystem &InFileSystem,
                                           const FStringView InName,
                                           const FStringView InParent,
                                           const TSpan<const FString> InSearchRoots ) noexcept
    {
        const FPath NamePath( InName );
        if ( NamePath.IsAbsolute() )
        {
            return InFileSystem.FileExists( NamePath ) ? TOptional<FPath>( NamePath ) : TOptional<FPath>();
        }

        if ( not InParent.empty() )
        {
            const FPath Candidate = FPath( InParent ).GetParent() / InName;
            if ( InFileSystem.FileExists( Candidate ) )
            {
                return TOptional<FPath>( Candidate );
            }
        }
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

    TOptional<FPath>
    ResolveExistingPath ( IFileSystem &InFileSystem, const FStringView InName, const TSpan<const FString> InSearchRoots ) noexcept
    {
        return ResolveExistingPath( InFileSystem, InName, FStringView(), InSearchRoots );
    }

} // namespace Filesystem

} // namespace Lumen
