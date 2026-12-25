/**
 * @file RenderPostFeatureChain.cpp
 * @brief Implements the ordered post-feature list.
 */

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderPostFeatureChain.hpp>

#include <Algo/Find.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

/** @brief Converts the error of a feature, and names the feature it comes from. */
Lumen::FRendererError MakeFeatureError ( const Lumen::FRenderPostFeature &InFeature,
                                         Lumen::FRenderExtensionError InError ) noexcept
{
    Lumen::FRendererError Error =
        Lumen::ConvertError( Lumen::Internal::TErrorTag<Lumen::FRendererError>{}, std::move( InError ) );
    Error.Message = InFeature.Name + ": " + Error.Message;
    return Error;
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderPostFeatureChain::Add ( IRenderFeatureHost &InHost,
                                                                                    FRenderPostFeature InFeature,
                                                                                    const FRenderExtent3D &InExtent ) noexcept
{
    if ( InFeature.Name.empty() or not InFeature.Feature.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "A post feature needs a non-empty name and a valid feature." );
    }
    const FStringView Name = InFeature.Name;
    if ( Algo::FindIf( Features, [Name] ( const FRenderPostFeature &Existing )
    {
        return Existing.Name == Name;
    } ) != nullptr ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidState,
                                InFeature.Name + ": a post feature with this name is already present." );
    }

    /**
     * INFO: Initialize before insertion so a failing feature never becomes part of the recorded chain.
     */

    FRenderExtensionExpected Initialized = InFeature.Feature->Initialize( InHost, InExtent );
    if ( not Initialized ) [[unlikely]]
    {
        return MakeUnexpected( MakeFeatureError( InFeature, std::move( Initialized ).Error() ) );
    }

    USize Position = Features.size();
    while ( Position > 0ULL and Features.at( Position - 1ULL ).Order > InFeature.Order )
    {
        --Position;
    }
    Features.insert( Features.begin() + static_cast<ISize>( Position ), std::move( InFeature ) );
    return {};
}

/* */

Lumen::Bool Lumen::FRenderPostFeatureChain::Remove ( const FStringView InName ) noexcept
{
    for ( USize Index = 0ULL; Index < Features.size(); ++Index )
    {
        if ( Features.at( Index ).Name == InName )
        {
            Features.erase( Features.begin() + static_cast<ISize>( Index ) );
            return true;
        }
    }
    return false;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderPostFeatureChain::Resize ( const FRenderExtent3D &InExtent ) noexcept
{
    TOptional<FRendererError> First;
    for ( FRenderPostFeature &Entry : Features )
    {
        FRenderExtensionExpected Resized = Entry.Feature->Resize( InExtent );
        if ( not Resized and not First ) [[unlikely]]
        {
            First.Emplace( MakeFeatureError( Entry, std::move( Resized ).Error() ) );
        }
    }
    if ( First ) [[unlikely]]
    {
        return MakeUnexpected( std::move( *First ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPostFeatureChain::Record ( const FRenderFrameExtensionContext &InContext ) noexcept
{
    for ( FRenderPostFeature &Entry : Features )
    {
        FRenderExtensionExpected Recorded = Entry.Feature->Record( InContext );
        if ( not Recorded ) [[unlikely]]
        {
            return MakeUnexpected( MakeFeatureError( Entry, std::move( Recorded ).Error() ) );
        }
    }
    return {};
}

/* */

void Lumen::FRenderPostFeatureChain::Commit ( const UInt64 InTimelineValue, FRenderFrameStatus &InOutStatus ) noexcept
{
    for ( FRenderPostFeature &Entry : Features )
    {
        Entry.Feature->Commit( InTimelineValue, InOutStatus );
    }
}

/* */

Lumen::Bool Lumen::FRenderPostFeatureChain::IsEmpty () const noexcept
{
    return Features.empty();
}

/* */

Lumen::USize Lumen::FRenderPostFeatureChain::GetCount () const noexcept
{
    return Features.size();
}
