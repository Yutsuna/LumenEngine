/**
 * @file HistoryRecord.glsl
 * @brief What a pixel remembers of its past samples, in 16 bytes.
 */

#ifndef LUMEN_PT_STORAGE_HISTORY_RECORD_GLSL
#define LUMEN_PT_STORAGE_HISTORY_RECORD_GLSL

#include <Lumen/Color/SharedExponent.glsl>

/** Largest number of samples a record counts: beyond, the average keeps following the last ones. */
const float HistoryMaxCount = 65535.0;
/** Steps the purity is stored in. */
const float HistoryPuritySteps = 31.0;
/** Largest deviation stored (the half-float maximum is 65504). */
const float HistoryMaxDeviation = 65000.0;
/** Most samples the short average keeps: the longest a change of the scene may linger in the long average. */
const float FastHistoryMax = 4.0;

/**
 * @struct FHistoryRecord
 * @brief Averages of the samples of a pixel.
 */
struct FHistoryRecord
{
    vec3 Color;      /**< Lighting (radiance over albedo) averaged so far. */
    float Count;     /**< Number of samples in the averages; 0 when there is none. */
    vec3 Fast;       /**< Lighting averaged over the last FastHistoryMax samples at most. */
    float Deviation; /**< Standard deviation of the luminance of the lighting of one sample. */
    float Purity;    /**< Share of the averages that comes from the surface the pixel shows: 1 off silhouettes. */
};

/* */

/**
 * @brief Record of a pixel without a past.
 */
FHistoryRecord MakeEmptyHistory ()
{
    FHistoryRecord Record;
    Record.Color     = vec3( 0.0 );
    Record.Count     = 0.0;
    Record.Fast      = vec3( 0.0 );
    Record.Deviation = 0.0;
    Record.Purity    = 1.0;
    return Record;
}

/* */

/**
 * @brief Standard deviation of the sample mean of a record (its deviation divided by sqrt of its sample count).
 */
float HistoryMeanDeviation ( const FHistoryRecord InRecord )
{
    return InRecord.Deviation / sqrt( InRecord.Count );
}

/* */

/**
 * @brief Packs a record: 60 bits of colour, 32 of short average, 16 of count, 15 of deviation, 5 of purity.
 */
uvec4 PackHistory ( const FHistoryRecord InRecord )
{
    const uvec2 Color    = PackSharedExponent18( InRecord.Color );
    const uint Count     = uint( clamp( InRecord.Count, 0.0, HistoryMaxCount ) );
    const uint Purity    = uint( clamp( InRecord.Purity * HistoryPuritySteps + 0.5, 0.0, HistoryPuritySteps ) );
    const uint Deviation = packHalf2x16( vec2( min( InRecord.Deviation, HistoryMaxDeviation ), 0.0 ) ) & 0x7FFFu;
    return uvec4( Color.x, Color.y | ( ( Count & 0xFu ) << 28u ), PackSharedExponent9( InRecord.Fast ),
                  ( Count >> 4u ) | ( Purity << 12u ) | ( Deviation << 17u ) );
}

/* */

/**
 * @brief Record packed by PackHistory.
 */
FHistoryRecord UnpackHistory ( const uvec4 InPacked )
{
    FHistoryRecord Record;
    Record.Color     = UnpackSharedExponent18( InPacked.xy );
    Record.Count     = float( ( InPacked.y >> 28u ) | ( ( InPacked.w & 0xFFFu ) << 4u ) );
    Record.Fast      = UnpackSharedExponent9( InPacked.z );
    Record.Deviation = unpackHalf2x16( InPacked.w >> 17u ).x;
    Record.Purity    = float( ( InPacked.w >> 12u ) & 0x1Fu ) / HistoryPuritySteps;
    return Record;
}

#endif // LUMEN_PT_STORAGE_HISTORY_RECORD_GLSL
