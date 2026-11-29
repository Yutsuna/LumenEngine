/**
 * @file PluginManifest.hpp
 * @brief Versioned C ABI entry point for same-toolchain C++ engine plugins.
 */

#pragma once

#include <Core/CoreTypes.hpp>

namespace Lumen
{
namespace Launch
{

    inline constexpr UInt32 PluginAbiVersion              = 1U;
    inline constexpr UInt32 PluginContractVersion         = 1U;
    inline constexpr const AnsiChar *PluginManifestSymbol = "LumenGetPluginManifest";

    /**
     * @struct FPluginDescriptor
     * @brief C-layout reference to a same-ABI C++ module descriptor.
     */
    struct FPluginDescriptor
    {
        UInt32 StructSize            = sizeof( FPluginDescriptor );
        const void *ModuleDescriptor = nullptr;
    };

    /**
     * @struct FPluginManifest
     * @brief Immutable plugin metadata valid only while its library is loaded.
     */
    struct FPluginManifest
    {
        UInt32 StructSize                    = sizeof( FPluginManifest );
        UInt32 AbiVersion                    = PluginAbiVersion;
        const AnsiChar *Name                 = nullptr;
        UInt32 DescriptorCount               = 0U;
        const FPluginDescriptor *Descriptors = nullptr;
    };

    using FGetPluginManifest = const FPluginManifest *( * )() noexcept;

} // namespace Launch
} // namespace Lumen
