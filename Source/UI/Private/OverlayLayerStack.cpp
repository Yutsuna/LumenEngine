/**
 * @file OverlayLayerStack.cpp
 * @brief Layer bookkeeping and composition.
 */

#include <OverlayLayerStack.hpp>

#include <Algo/Find.hpp>
#include <Algo/Sort.hpp>

/**
 * Public
 */

void Lumen::UI::FOverlayLayerStack::Submit ( const FOverlayLayer &InLayer ) noexcept
{
    FEntry *const Existing = Algo::FindIf( Entries, [&InLayer] ( const FEntry &InEntry ) noexcept -> Bool
    {
        return InEntry.Name == InLayer.Name;
    } );

    if ( Existing != nullptr )
    {
        /**
         * INFO: Assignment reuses the capacity of the previous frame of this layer.
         */
        Existing->Frame          = InLayer.Frame;
        Existing->FontGeneration = InLayer.FontGeneration;
        if ( Existing->Order != InLayer.Order )
        {
            Existing->Order = InLayer.Order;
            SortByOrder();
        }
        return;
    }

    Entries.push_back(
        { .Name = InLayer.Name, .Order = InLayer.Order, .FontGeneration = InLayer.FontGeneration, .Frame = InLayer.Frame } );
    SortByOrder();
}

/* */

Lumen::Bool Lumen::UI::FOverlayLayerStack::Remove ( const FStringView InName ) noexcept
{
    const FEntry *const Existing = Algo::FindIf( Entries, [InName] ( const FEntry &InEntry ) noexcept -> Bool
    {
        return FStringView( InEntry.Name ) == InName;
    } );
    if ( Existing == nullptr )
    {
        return false;
    }
    Entries.erase( Entries.begin() + ( Existing - Entries.data() ) );
    return true;
}

/* */

Lumen::Bool Lumen::UI::FOverlayLayerStack::IsEmpty () const noexcept
{
    return Entries.empty();
}

/* */

Lumen::USize Lumen::UI::FOverlayLayerStack::GetCount () const noexcept
{
    return Entries.size();
}

/* */

void Lumen::UI::FOverlayLayerStack::Merge ( FRenderOverlayFrame &OutFrame, const UInt64 InFontGeneration ) const noexcept
{
    OutFrame.Clear();
    for ( const FEntry &Entry : Entries )
    {
        if ( Entry.FontGeneration != InFontGeneration )
        {
            continue;
        }
        const UInt32 VertexBase = static_cast<UInt32>( OutFrame.Vertices.size() );
        const UInt32 IndexBase  = static_cast<UInt32>( OutFrame.Indices.size() );

        OutFrame.Vertices.insert( OutFrame.Vertices.end(), Entry.Frame.Vertices.begin(), Entry.Frame.Vertices.end() );
        for ( const UInt32 Index : Entry.Frame.Indices )
        {
            OutFrame.Indices.push_back( VertexBase + Index );
        }
        for ( FOverlayDraw Draw : Entry.Frame.Draws )
        {
            Draw.FirstIndex += IndexBase;
            OutFrame.Draws.push_back( Draw );
        }
    }
}

/**
 * Private
 */

void Lumen::UI::FOverlayLayerStack::SortByOrder () noexcept
{
    Algo::StableSort( Entries, [] ( const FEntry &InLeft, const FEntry &InRight ) noexcept -> Bool
    {
        return InLeft.Order < InRight.Order;
    } );
}
