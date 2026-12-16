/**
 * @file LogSink.cpp
 * @brief Implementation of the RAII log sink registration.
 */

#include <Logging/LogSink.hpp>
#include <Logging/Logger.hpp>

#include <utility>

/**
 * Public
 */

Lumen::FLogSinkRegistration::FLogSinkRegistration ( FLogSinkRegistration &&InOther ) noexcept
    : Sink( std::exchange( InOther.Sink, nullptr ) )
{
    /** Empty */
}

/* */

Lumen::FLogSinkRegistration &Lumen::FLogSinkRegistration::operator=( FLogSinkRegistration &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        Sink = std::exchange( InOther.Sink, nullptr );
    }
    return *this;
}

/* */

Lumen::FLogSinkRegistration::~FLogSinkRegistration () noexcept
{
    Reset();
}

/* */

void Lumen::FLogSinkRegistration::Reset () noexcept
{
    if ( Sink != nullptr )
    {
        FLogger::GetInstance().RemoveSink( *std::exchange( Sink, nullptr ) );
    }
}

/**
 * Private
 */

Lumen::FLogSinkRegistration::FLogSinkRegistration ( ILogSink &InSink ) noexcept : Sink( &InSink )
{
    /** Empty */
}
