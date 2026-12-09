/**
 * @file IRHIModule.hpp
 * @brief Declares the entry point implemented by every RHI backend module.
 */
#pragma once

#include <RHIExport.hpp>

#include <Core/CoreTypes.hpp>
#include <Memory/SharedPtr.hpp>

#include <RHI/Module/RHIAdapterInfo.hpp>
#include <RHI/Module/RHIDeviceDesc.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;

    /**
     * @class IRHIModule
     * @brief Backend module responsible for discovery and device creation.
     */
    class RHI_EXPORT IRHIModule
    {
    public:

        virtual ~IRHIModule () noexcept = default;

        /** @return All currently visible adapters, or a discovery failure. */
        [[nodiscard]] virtual TExpected<TVector<FRHIAdapterInfo>, FRHIError> EnumerateAdapters () const noexcept = 0;

        /** @brief Creates a device after validating the requested adapter and capabilities. */
        [[nodiscard]] virtual TExpected<TSharedRef<IRHIDevice>, FRHIError>
        CreateDevice ( const FRHIDeviceDesc &InDesc ) noexcept = 0;
    };

} // namespace RHI

} // namespace Lumen
