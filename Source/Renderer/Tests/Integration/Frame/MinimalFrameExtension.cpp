/**
 * @file MinimalFrameExtension.cpp
 * @brief Allocation site for the minimal feature test double.
 */

#include <Integration/Frame/MinimalFrameExtension.hpp>

namespace Lumen
{

TSharedPtr<FMinimalFrameExtension> MakeMinimalFrameExtension () noexcept
{
    return MakeShared<FMinimalFrameExtension>();
}

} // namespace Lumen
