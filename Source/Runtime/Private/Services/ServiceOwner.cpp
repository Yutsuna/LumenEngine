/**
 * @file ServiceOwner.cpp
 * @brief Identity of the modules a provider holds state for.
 */

#include <Services/ServiceOwner.hpp>

#include <format>

/**
 * Public
 */

Lumen::Runtime::TRuntimeResult<Lumen::FStringView> Lumen::RequireServiceOwner ( const Runtime::FBusRequestContext &InContext,
                                                                                const FStringView InTopicName ) noexcept
{
    if ( InContext.Caller.empty() ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        std::format( "{} requires a named calling module.", InTopicName ) );
    }
    return InContext.Caller;
}
