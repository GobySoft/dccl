// Copyright 2026:
//   GobySoft, LLC (2013-)
//   Community contributors (see AUTHORS file)
// File authors:
//   Toby Schneider <toby@gobysoft.org>
//
//
// This file is part of the Dynamic Compact Control Language Library
// ("DCCL").
//
// DCCL is free software: you can redistribute it and/or modify
// it under the terms of the GNU Lesser General Public License as published by
// the Free Software Foundation, either version 2.1 of the License, or
// (at your option) any later version.
//
// DCCL is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU Lesser General Public License for more details.
//
// You should have received a copy of the GNU Lesser General Public License
// along with DCCL.  If not, see <http://www.gnu.org/licenses/>.

#ifndef DCCL_UNITS_QUANTITY_CAST_H
#define DCCL_UNITS_QUANTITY_CAST_H

#include <cmath>
#include <type_traits>

#include <boost/units/quantity.hpp>

namespace dccl
{
namespace units
{
namespace detail
{
template <typename T> struct is_integer_quantity : std::false_type
{
};
template <typename Unit, typename Value>
struct is_integer_quantity<boost::units::quantity<Unit, Value>> : std::is_integral<Value>
{
};

template <typename To, typename From> struct is_same_unit : std::false_type
{
};
template <typename Unit, typename ToValue, typename FromValue>
struct is_same_unit<boost::units::quantity<Unit, ToValue>, boost::units::quantity<Unit, FromValue>>
    : std::true_type
{
};

struct convert
{
};
struct copy_integer
{
};
struct round_to_integer
{
};

template <typename To, typename From>
struct cast_kind : std::conditional<!is_integer_quantity<To>::value, convert,
                                    typename std::conditional<is_integer_quantity<From>::value &&
                                                                  is_same_unit<To, From>::value,
                                                              copy_integer, round_to_integer>::type>
{
};

template <typename To, typename From> To round_quantity_cast(const From& from, convert)
{
    return To(from);
}

template <typename To, typename From> To round_quantity_cast(const From& from, copy_integer)
{
    return To::from_value(static_cast<typename To::value_type>(from.value()));
}

template <typename To, typename From> To round_quantity_cast(const From& from, round_to_integer)
{
    return To::from_value(static_cast<typename To::value_type>(
        std::round(boost::units::quantity<typename To::unit_type, double>(from).value())));
}
} // namespace detail

// Converts as To(from) does, but rounds (rather than truncates) into a quantity of integers.
// Integers in the same unit never pass through a double, which can't hold every 64-bit value.
template <typename To, typename From> To round_quantity_cast(const From& from)
{
    return detail::round_quantity_cast<To>(from, typename detail::cast_kind<To, From>::type());
}

} // namespace units
} // namespace dccl

#endif
