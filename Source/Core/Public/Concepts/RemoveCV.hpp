/**
 * @file RemoveCv.hpp
 * @brief Remove CV qualifiers from a type
 */

#pragma once

namespace Lumen
{

template <typename TObjectType> struct TRemoveCvV
{
    using Type = TObjectType;
};
template <typename TObjectType> struct TRemoveCvV<const TObjectType>
{
    using Type = TObjectType;
};
template <typename TObjectType> struct TRemoveCvV<volatile TObjectType>
{
    using Type = TObjectType;
};
template <typename TObjectType> struct TRemoveCvV<const volatile TObjectType>
{
    using Type = TObjectType;
};

template <typename TObjectType> using TRemoveCVvVT = TRemoveCvV<TObjectType>::Type;

} // namespace Lumen
