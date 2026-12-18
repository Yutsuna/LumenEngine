/**
 * @file RenderPostFeatureChain.cpp
 * @brief Implements the ordered post-feature list.
 */

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderPostFeatureChain.hpp>

#include <Algo/Find.hpp>

#include <utility>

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
        return RendererFailure( ERendererError::InvalidState, "A post feature with this name is already present." );
    }

    /**
     * INFO: Initialize before insertion so a failing feature never becomes part of the recorded chain.
     */

    LUMEN_TRY( InFeature.Feature->Initialize( InHost, InExtent ) );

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
            FRendererError Error = ConvertError( Internal::TErrorTag<FRendererError>{}, std::move( Resized ).Error() );
            Error.Message        = Entry.Name + ": " + Error.Message;
            First.Emplace( std::move( Error ) );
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
            FRendererError Error = ConvertError( Internal::TErrorTag<FRendererError>{}, std::move( Recorded ).Error() );
            Error.Message        = Entry.Name + ": " + Error.Message;
            return MakeUnexpected( std::move( Error ) );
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
