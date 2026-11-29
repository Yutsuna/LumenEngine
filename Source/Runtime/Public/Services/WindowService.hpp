/**
 * @file WindowService.hpp
 * @brief Public window control contract without exposing an owning native window.
 */

#pragma once

#include <Delegates/MulticastDelegate.hpp>
#include <Generic/GenericNativeWindowHandles.hpp>
#include <Maths/Vec.hpp>
#include <RuntimeExport.hpp>
#include <String/StringView.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace Launch
{

    /**
     * @class IWindowService
     * @brief Controls one native window and publishes its game-thread resize events.
     */
    class RUNTIME_EXPORT IWindowService
    {
    public:

        using FResizeEvent = TMulticastDelegate<Maths::FVec2i>;

        virtual ~IWindowService () noexcept = default;

    public:

        [[nodiscard]] virtual Maths::FVec2i GetExtent () const noexcept                          = 0;
        [[nodiscard]] virtual TOptional<FNativeWindowHandles> GetNativeHandles () const noexcept = 0;
        virtual void SetTitle ( FStringView InTitle ) noexcept                                   = 0;
        [[nodiscard]] virtual FResizeEvent &OnResized () noexcept                                = 0;
    };

} // namespace Launch

} // namespace Lumen
