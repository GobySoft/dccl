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

// Sets each field of UdunitsBoostMsg through the Boost Units mutator translated from its
// (dccl.field).udunits, and checks the stored value.

#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <type_traits>

// Included first, so that the conversions used below are the ones that the generated header
// brings in by itself: Boost Units defines kelvin to degC only when SI comes before Celsius.
#include "dccl/test/pb_plugin/udunits_boost.pb.h"

#include <boost/units/base_units/imperial/foot.hpp>
#include <boost/units/base_units/metric/knot.hpp>
#include <boost/units/systems/angle/degrees.hpp>
#include <boost/units/systems/information.hpp>
#include <boost/units/systems/si/prefixes.hpp>
#include <boost/units/systems/temperature/celsius.hpp>
#include <boost/units/systems/temperature/fahrenheit.hpp>

namespace
{
int failures = 0;

void check(const std::string& what, double actual, double expected)
{
    if (std::abs(actual - expected) > 1e-6 * std::max(1.0, std::abs(expected)))
    {
        std::cerr << "FAIL: " << what << ": expected " << expected << ", got " << actual
                  << std::endl;
        ++failures;
    }
    else
    {
        std::cout << "ok: " << what << std::endl;
    }
}

// for values that a double (and so check()) can't tell apart
template <typename Int> void check_exact(const std::string& what, Int actual, Int expected)
{
    if (actual != expected)
    {
        std::cerr << "FAIL: " << what << ": expected " << expected << ", got " << actual
                  << std::endl;
        ++failures;
    }
    else
    {
        std::cout << "ok: " << what << std::endl;
    }
}
} // namespace

int main()
{
    using namespace boost::units;
    using boost::units::si::meters;
    using boost::units::si::seconds;
    const double pi = std::acos(-1.0);
    const double knot_in_m_per_s = 1852.0 / 3600;
    const auto knot = metric::knot_base_unit::unit_type();

    dccl::test::plugin::UdunitsBoostMsg msg;

    msg.set_speed_with_units(1 * si::meters_per_second);
    check("knot", msg.speed(), 1 / knot_in_m_per_s);
    check("knot read back in knots",
          msg.speed_with_units<quantity<metric::knot_base_unit::unit_type>>().value(),
          1 / knot_in_m_per_s);
    msg.set_speed_with_units(3 * knot);
    check("knot set in knots", msg.speed(), 3);

    msg.set_distance_with_units(1500 * meters);
    check("km on an integer field rounds", msg.distance(), 2);
    msg.set_distance_with_units(1499 * meters);
    check("km on an integer field rounds down", msg.distance(), 1);
    check("km read back in km", msg.distance_with_units().value(), 1);
    check("km read back in m", msg.distance_with_units<quantity<si::length>>().value(), 1000);
    msg.set_whole_meters_with_units(2.7 * meters);
    check("m on an integer field rounds", msg.whole_meters(), 3);
    msg.set_whole_meters_with_units(-2.7 * meters);
    check("m on an integer field rounds a negative value", msg.whole_meters(), -3);
    check("m read back", msg.whole_meters_with_units().value(), -3);

    // An integer field in a power of ten of the SI unit is a quantity of integers in that unit,
    // so a value read in the field's own unit never passes through a double. Microseconds since
    // 1970 are the case that matters: as double seconds they are only good to 0.24 us, which
    // truncated to one microsecond low for about a third of all values.
    using micro_time_unit = decltype(si::micro * seconds);
    using micro_time = quantity<micro_time_unit, std::int64_t>;
    static_assert(std::is_same<decltype(msg.time_with_units()),
                               quantity<micro_time_unit, google::protobuf::uint64>>::value,
                  "an integer microsecond field must be a quantity of integer microseconds");
    int time_mismatches = 0;
    for (std::int64_t us = 1800000000000000; us < 1800000000000000 + 100000; us += 7)
    {
        msg.set_time_with_units(micro_time::from_value(us));
        if (msg.time() != static_cast<google::protobuf::uint64>(us) ||
            msg.time_with_units<micro_time>().value() != us ||
            msg.time_with_units().value() != msg.time())
            ++time_mismatches;
    }
    check_exact("microseconds since 1970 read back exactly", time_mismatches, 0);

    // beyond 2^53, where a double can no longer hold every integer
    const google::protobuf::uint64 big_time = 18446744073709551557ull;
    msg.set_time(big_time);
    check_exact("a 64-bit microsecond value read back exactly", msg.time_with_units().value(),
                big_time);
    const std::int64_t big_ns = 9007199254740993; // 2^53 + 1
    msg.set_time_ns_with_units(
        quantity<decltype(si::nano * seconds), std::int64_t>::from_value(big_ns));
    check_exact("a 64-bit nanosecond value set exactly", msg.time_ns(),
                static_cast<google::protobuf::int64>(big_ns));

    msg.set_time_with_units(1.5 * seconds);
    check_exact<google::protobuf::uint64>("us set in s", msg.time(), 1500000);
    check("us read back in s", msg.time_with_units<quantity<si::time>>().value(), 1.5);
    msg.set_time_with_units(2.0000007 * seconds);
    check_exact<google::protobuf::uint64>("us set in s rounds", msg.time(), 2000001);
    msg.set_time_ns_with_units(micro_time::from_value(3));
    check_exact<google::protobuf::int64>("ns set in us", msg.time_ns(), 3000);
    msg.set_time_ns(2600);
    check_exact<std::int64_t>("ns read back in whole us rounds",
                              msg.time_ns_with_units<micro_time>().value(), 3);

    msg.add_ranges_with_units(1.237 * meters);
    msg.add_ranges_with_units(0 * meters);
    msg.set_ranges_with_units(1, -0.456 * meters);
    check("repeated cm added", msg.ranges(0), 124);
    check("repeated cm set", msg.ranges(1), -46);
    check("repeated cm read back in cm", msg.ranges_with_units(0).value(), 124);
    check("repeated cm read back in m", msg.ranges_with_units<quantity<si::length>>(1).value(),
          -0.46);

    msg.set_mass_with_units(1.2346 * si::kilograms);
    check("g on an integer field", msg.mass(), 1235);
    check("g read back in kg", msg.mass_with_units<quantity<si::mass>>().value(), 1.235);

    msg.set_battery_with_units(quantity<si::dimensionless>(0.756));
    check("percent on an integer field", msg.battery(), 76);
    check("percent read back as a fraction",
          msg.battery_with_units<quantity<si::dimensionless>>().value(), 0.76);

    // An integer field in degrees is a quantity of integers in degrees
    using whole_degrees = quantity<degree::plane_angle, int>;
    int degree_mismatches = 0;
    for (int deg = -360; deg <= 360; ++deg)
    {
        msg.set_whole_degrees(deg);
        if (msg.whole_degrees_with_units<whole_degrees>().value() != deg)
            ++degree_mismatches;
    }
    check_exact("degrees read back in whole degrees", degree_mismatches, 0);
    msg.set_whole_degrees_with_units(pi / 2 * si::radians);
    check_exact("whole degrees set in radians", msg.whole_degrees(), 90);
    check_exact("whole degrees read back", msg.whole_degrees_with_units().value(), 90);

    msg.set_whole_celsius_with_units(300.4 * absolute<si::temperature>());
    check_exact("whole degC set in K rounds", msg.whole_celsius(), 27);
    check_exact("whole degC read back", msg.whole_celsius_with_units().value(), 27);
    check("whole degC read back in K",
          msg.whole_celsius_with_units<quantity<absolute<si::temperature>>>().value(), 300.15);

    // Any other unit that isn't a power of ten is converted through the SI unit, but reading it
    // as a quantity of integers rounds
    msg.set_whole_feet(5);
    check("ft read back in m", msg.whole_feet_with_units().value(), 1.524);
    check_exact("ft read back in whole m rounds",
                msg.whole_feet_with_units<quantity<si::length, int>>().value(), 2);

    msg.set_water_temperature_with_units(300 * absolute<si::temperature>());
    check("degC", msg.water_temperature(), 300 - 273.15);
    check("degC read back", msg.water_temperature_with_units().value(), 300 - 273.15);
    check("degC read back in K",
          msg.water_temperature_with_units<quantity<absolute<si::temperature>>>().value(), 300);
    msg.set_air_temperature_with_units(273.15 * absolute<si::temperature>());
    check("degF", msg.air_temperature(), 32);
    msg.set_air_temperature_with_units(212 * absolute<fahrenheit::temperature>());
    check("degF set in degF", msg.air_temperature(), 212);
    msg.set_temperature_change_with_units(5 * si::kelvin);
    check("K as a temperature difference", msg.temperature_change(), 5);
    msg.set_acceleration_with_units(9.81 * si::meters_per_second_squared);
    check("m s-2", msg.acceleration(), 9.81);
    msg.add_depths_with_units(1 * meters);
    msg.add_depths_with_units(2 * imperial::foot_base_unit::unit_type());
    msg.set_depths_with_units(0, 0.3048 * meters);
    check("repeated ft", msg.depths(0), 1);
    check("repeated ft added", msg.depths(1), 2);
    check("repeated ft read back in m", msg.depths_with_units(1).value(), 0.6096);
    msg.set_pressure_with_units(101325 * si::pascals);
    check("dbar on a float field", msg.pressure(), 10.1325);

    // Fields in degrees, degC and degF keep that unit, so a value set or read in it is not
    // converted. Through radians, 90 degrees came back as 89.999999999994, since Boost Units'
    // degree is only good to 12 digits.
    int native_mismatches = 0;
    for (int i = -1800; i <= 1800; ++i)
    {
        const double value = i / 10.0 + 1e-7 * i;
        using degrees = quantity<degree::plane_angle>;
        msg.set_heading_with_units(value * degree::degrees);
        msg.set_latitude_with_units(value * degree::degrees);
        if (msg.heading() != value || msg.heading_with_units().value() != value ||
            msg.heading_with_units<degrees>().value() != value || msg.latitude() != value ||
            msg.latitude_with_units<degrees>().value() != value)
            ++native_mismatches;

        using celsius_temperature = quantity<absolute<celsius::temperature>>;
        msg.set_water_temperature_with_units(value * absolute<celsius::temperature>());
        if (msg.water_temperature() != value ||
            msg.water_temperature_with_units().value() != value ||
            msg.water_temperature_with_units<celsius_temperature>().value() != value)
            ++native_mismatches;

        msg.set_air_temperature_with_units(value * absolute<fahrenheit::temperature>());
        if (msg.air_temperature() != value || msg.air_temperature_with_units().value() != value)
            ++native_mismatches;
    }
    check_exact("degree, degC and degF set and read back exactly", native_mismatches, 0);

    msg.set_heading_with_units(pi / 2 * si::radians);
    check("degree", msg.heading(), 90);
    check("degree read back in radians",
          msg.heading_with_units<quantity<si::plane_angle>>().value(), pi / 2);
    check("degree read back in degrees",
          msg.heading_with_units<quantity<degree::plane_angle>>().value(), 90);
    msg.set_turn_rate_with_units(1 * si::radians_per_second);
    check("degree/s", msg.turn_rate(), 180 / pi);
    msg.set_propeller_speed_with_units(2 * pi * si::radians_per_second);
    check("rpm", msg.propeller_speed(), 60);
    msg.set_bearing_error_with_units(1 * degree::degrees);
    check("arc minute", msg.bearing_error(), 60);
    msg.set_pitch_with_units(0.5 * si::radians);
    check("mrad", msg.pitch(), 500);
    msg.set_latitude_with_units(pi / 4 * si::radians);
    check("degree_north", msg.latitude(), 45);
    msg.set_longitude_with_units(pi / 4 * si::radians);
    check("degree_east", msg.longitude(), 45);
    msg.set_west_longitude_with_units(pi / 4 * si::radians);
    check("degree_west stores east as negative", msg.west_longitude(), -45);
    msg.set_beam_width_with_units(2 * si::steradians);
    check("sr", msg.beam_width(), 2);
    msg.set_luminous_flux_with_units(3 * si::lumens);
    check("lm", msg.luminous_flux(), 3);
    msg.set_illuminance_with_units(4 * si::lux);
    check("lux", msg.illuminance(), 4);

    msg.set_data_rate_with_units(800 * information::bits / seconds);
    check("byte/s", msg.data_rate(), 100);
    msg.set_storage_with_units(3000 * information::bytes);
    check("kilobyte", msg.storage(), 3);
    msg.set_bits_with_units(2 * information::bytes);
    check("bit", msg.bits(), 16);

    msg.set_fraction_with_units(0.25 * si::dimensionless());
    check("percent", msg.fraction(), 25);
    msg.set_concentration_with_units(1e-6 * si::dimensionless());
    check("ppm", msg.concentration(), 1);
    msg.set_absolute_salinity_with_units(0.035 * si::dimensionless());
    check("g/kg", msg.absolute_salinity(), 35);
    msg.set_ratio_with_units(0.5 * si::dimensionless());
    check("1", msg.ratio(), 0.5);

    if (failures)
    {
        std::cerr << failures << " failure(s)" << std::endl;
        return 1;
    }
    std::cout << "all tests passed" << std::endl;
    return 0;
}
