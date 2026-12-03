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
// tests (dccl.field).dynamic_conditions.decoded_default

#include <cassert>
#include <iostream>

#include "../../codec.h"

#if CODEC_VERSION == 3
#include "test3.pb.h"
#elif CODEC_VERSION == 4
#include "test4.pb.h"
#elif CODEC_VERSION == 5
#include "test5.pb.h"
#endif

using namespace dccl::test;

dccl::Codec codec;

Header round_trip(const Header& msg_in)
{
    std::cout << "in:  " << msg_in.ShortDebugString() << std::endl;
    std::string encoded;
    codec.encode(&encoded, msg_in);
    Header msg_out;
    codec.decode(encoded, &msg_out);
    std::cout << "out: " << msg_out.ShortDebugString() << std::endl;
    return msg_out;
}

// every field that is omitted when routing < 2 is set to its decoded_default
Header sentinel_header(unsigned routing)
{
    Header msg;
    msg.set_routing(routing);
    msg.set_link_destination(0);
    msg.set_offset(-5);
    msg.set_depth(12.5);
    msg.set_flag(true);
    msg.set_kind(BROADCAST);
    msg.set_name("none");
    msg.set_data(std::string("\x01\x02", 2));
    msg.mutable_sub()->set_v(42);
    msg.set_opt_field(7);
    return msg;
}

template <typename Msg> void expect_load_failure()
{
    try
    {
        codec.load<Msg>();
    }
    catch (dccl::Exception& e)
    {
        std::cout << Msg::descriptor()->name() << " failed to load as expected: " << e.what()
                  << std::endl;
        assert(std::string(e.what()).find("decoded_default") != std::string::npos);
        return;
    }
    std::cerr << Msg::descriptor()->name() << " loaded, but should have failed" << std::endl;
    assert(false);
}

int main(int /*argc*/, char* /*argv*/[])
{
    dccl::dlog.connect(dccl::logger::WARN_PLUS, &std::cerr);

    codec.load<Header>();

    // omitted fields are set to decoded_default, so the decoded message is initialized
    {
        Header msg_in = sentinel_header(1);
        msg_in.set_relay(9);
        Header msg_out = round_trip(msg_in);
        assert(msg_out.IsInitialized());
        assert(msg_out.has_link_destination() && msg_out.link_destination() == 0);
        assert(msg_out.has_offset() && msg_out.offset() == -5);
        assert(msg_out.has_depth() && msg_out.depth() == 12.5);
        assert(msg_out.has_flag() && msg_out.flag());
        assert(msg_out.has_kind() && msg_out.kind() == BROADCAST);
        assert(msg_out.has_name() && msg_out.name() == "none");
        assert(msg_out.has_data() && msg_out.data() == std::string("\x01\x02", 2));
        assert(msg_out.has_sub() && msg_out.sub().v() == 42 && !msg_out.sub().has_w());
        assert(msg_out.has_opt_field() && msg_out.opt_field() == 7);
        assert(!msg_out.has_no_default());
        // relay's condition reads link_destination, which the caller set to its decoded_default
        assert(msg_out.has_relay() && msg_out.relay() == 9);
        assert(msg_out.SerializeAsString() == msg_in.SerializeAsString());

        // omitting costs no bits
        assert(codec.size(msg_in) == 2);
    }

    // values the caller set on omitted fields are replaced by decoded_default, including for
    // later conditions on encode: relay's reads link_destination, which decodes as 0
    {
        Header msg_in;
        msg_in.set_routing(0);
        msg_in.set_link_destination(3);
        msg_in.set_offset(9);
        msg_in.set_depth(99.1);
        msg_in.set_flag(false);
        msg_in.set_kind(KIND_A);
        msg_in.set_name("abc");
        msg_in.set_data("z");
        msg_in.mutable_sub()->set_v(1);
        msg_in.mutable_sub()->set_w(2);
        msg_in.set_opt_field(1);
        msg_in.set_no_default(4);
        msg_in.set_relay(5);
        Header msg_out = round_trip(msg_in);
        Header expected = sentinel_header(0);
        expected.set_relay(5);
        assert(msg_out.SerializeAsString() == expected.SerializeAsString());

        // the encoder works on its own copy
        assert(msg_in.link_destination() == 3);

        std::string encoded;
        codec.encode(&encoded, msg_in);
        assert(codec.size(msg_in) == encoded.size());
        assert(codec.size(msg_in) == codec.size(msg_out));
        assert(codec.size_bits(msg_in) == codec.size_bits(msg_out));
    }

    // the same within a sub-message
    {
        Header msg_in = sentinel_header(0);
        msg_in.mutable_inner()->set_mode(0);
        msg_in.mutable_inner()->set_x(9);
        msg_in.mutable_inner()->set_y(4);
        Header msg_out = round_trip(msg_in);
        assert(msg_out.inner().x() == 2 && msg_out.inner().y() == 4);
        assert(msg_in.inner().x() == 9);

        msg_in.mutable_inner()->set_mode(1);
        msg_out = round_trip(msg_in);
        assert(msg_out.inner().x() == 9 && !msg_out.inner().has_y());
    }

    // fields that are sent decode to the values sent
    {
        Header msg_in;
        msg_in.set_routing(3);
        msg_in.set_link_destination(11);
        msg_in.set_offset(-9);
        msg_in.set_depth(42.3);
        msg_in.set_flag(false);
        msg_in.set_kind(KIND_B);
        msg_in.set_name("abcdefgh");
        msg_in.set_data("wxyz");
        msg_in.mutable_sub()->set_v(5);
        msg_in.mutable_sub()->set_w(6);
        msg_in.set_opt_field(2);
        msg_in.set_no_default(4);
        Header msg_out = round_trip(msg_in);
        assert(msg_out.SerializeAsString() == msg_in.SerializeAsString());

        // a truncated message still fails to decode rather than taking the defaults
        std::string encoded;
        codec.encode(&encoded, msg_in);
        for (std::size_t length : {std::size_t(1), encoded.size() / 2})
        {
            bool threw = false;
            try
            {
                Header truncated_out;
                codec.decode(encoded.substr(0, length), &truncated_out);
            }
            catch (dccl::Exception& e)
            {
                threw = true;
            }
            assert(threw);
        }
    }

    // without decoded_default, an omitted field is left unset
    {
        Header msg_in = sentinel_header(0);
        msg_in.set_no_default(4);
        Header msg_out = round_trip(msg_in);
        assert(!msg_out.has_no_default());
    }

    expect_load_failure<BadNoOmitCondition>();
    expect_load_failure<BadRepeated>();
#if CODEC_VERSION >= 4
    expect_load_failure<BadOneof>();
#endif
    expect_load_failure<BadParse>();
    expect_load_failure<BadAboveMax>();
    expect_load_failure<BadBelowMin>();
    expect_load_failure<BadEnum>();
    expect_load_failure<BadStringLength>();
    expect_load_failure<BadSubMessage>();
    expect_load_failure<BadBool>();
    expect_load_failure<BadCodecVersion2>();

    std::cout << "all tests passed" << std::endl;
}
