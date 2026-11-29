/**
 * @file WindowTitle.hpp
 * @brief Game-thread window title presentation for Lumina.
 */

#pragma once

#include <Services/WindowService.hpp>

#include <Templates/Optional.hpp>

namespace Lumen
{

/**
 * @class FLuminaWindowTitle
 * @brief Formats and publishes a sample counter into an optional window title.
 */
class FLuminaWindowTitle final
{
public:

    explicit FLuminaWindowTitle ( Launch::IWindowService *InWindow ) noexcept;

    /**
     * @brief Publishes the title again only when the sample count changed.
     * @param InSampleCount The current sample count.
     */
    void Update ( UInt64 InSampleCount ) noexcept;

private:

    Launch::IWindowService *Window = nullptr;
    TOptional<UInt64> LastSampleCount;
};

} // namespace Lumen
