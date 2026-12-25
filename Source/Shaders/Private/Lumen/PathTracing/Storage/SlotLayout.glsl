/**
 * @file SlotLayout.glsl
 * @brief Where a pixel lives in the per-pixel textures.
 */

#ifndef LUMEN_PT_STORAGE_SLOT_LAYOUT_GLSL
#define LUMEN_PT_STORAGE_SLOT_LAYOUT_GLSL

#include <Lumen/Camera/ShadedPixel.glsl>

/**
 * @brief Size in texels of one slot.
 */
ivec2 SlotExtent ()
{
    return ( ivec2( Frame.Resolve.InternalExtent ) + ( LUMEN_PT_SLOT_SIDE - 1 ) ) / LUMEN_PT_SLOT_SIDE;
}

/* */

/**
 * @brief Offset of a slot's pixel inside its 2x2 block.
 */
ivec2 SlotOffset ( const int InSlot )
{
    return ivec2( InSlot & 1, InSlot >> 1 );
}

/* */

/**
 * @brief Last cell of the slot whose pixels lie at InSlotPixel (SlotOffset) in their blocks, inside the image.
 */
ivec2 LastSlotCell ( const ivec2 InSlotPixel )
{
    return ( LastShadedPixel() - InSlotPixel ) / LUMEN_PT_SLOT_SIDE;
}

/* */

/**
 * @brief Slot a pixel belongs to.
 */
int PixelSlot ( const ivec2 InPixel )
{
    return ( InPixel.x & 1 ) + 2 * ( InPixel.y & 1 );
}

/* */

/**
 * @brief Texel of a pixel.
 */
ivec2 PixelToTexel ( const ivec2 InPixel )
{
    return ( InPixel >> 1 ) + ( InPixel & 1 ) * SlotExtent();
}

/* */

/**
 * @brief Pixel stored in a texel.
 */
ivec2 TexelToPixel ( const ivec2 InTexel )
{
    const ivec2 Extent = SlotExtent();
    const ivec2 Offset = InTexel / Extent;
    return ( InTexel - Offset * Extent ) * LUMEN_PT_SLOT_SIDE + Offset;
}

/* */

/**
 * @brief Offset of the texels of a slot in one copy of its history.
 */
ivec2 HistoryOrigin ( const int InSlot, const int InCopy )
{
    const ivec2 Extent = SlotExtent();
    return SlotOffset( InSlot ) * Extent + ivec2( 0, InCopy * LUMEN_PT_SLOT_SIDE * Extent.y );
}

/* */

/**
 * @brief Texel of a pixel in the current copy of its history.
 */
ivec2 PixelToHistoryTexel ( const ivec2 InPixel )
{
    const int Slot = PixelSlot( InPixel );
    return HistoryOrigin( Slot, Frame.Slots.Copies[Slot] ) + ( InPixel >> 1 );
}

/* */

/**
 * @brief Whether a pixel lies in the image.
 */
bool IsInsideImage ( const ivec2 InPixel )
{
    return all( greaterThanEqual( InPixel, ivec2( 0 ) ) ) && all( lessThan( InPixel, ivec2( Frame.Resolve.InternalExtent ) ) );
}

#endif // LUMEN_PT_STORAGE_SLOT_LAYOUT_GLSL
