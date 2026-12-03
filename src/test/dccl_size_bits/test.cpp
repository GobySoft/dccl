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
// tests Codec::size_bits, max_size_bits and min_size_bits

#include <cassert>
#include <iostream>

#include "../../codec.h"

#if CODEC_VERSION == 4
#include "test4.pb.h"
#elif CODEC_VERSION == 5
#include "test5.pb.h"
#endif

using namespace dccl::test;

dccl::Codec codec;

// checks size_bits against hand-computed head and body bit counts and against the encoded string
void check(const google::protobuf::Message& msg, unsigned expected_head_bits,
           unsigned expected_body_bits, unsigned expected_size_bits)
{
    std::cout << msg.GetDescriptor()->name() << " {" << msg.ShortDebugString() << "}" << std::endl;

    unsigned head_bits = 0, body_bits = 0;
    const unsigned bits = codec.size_bits(msg, &head_bits, &body_bits);
    std::cout << "  head: " << head_bits << ", body: " << body_bits << ", size_bits: " << bits
              << ", size: " << codec.size(msg) << std::endl;

    assert(head_bits == expected_head_bits);
    assert(body_bits == expected_body_bits);
    assert(bits == expected_size_bits);
    assert(codec.size_bits(msg) == bits);

    assert(codec.size(msg) == dccl::ceil_bits2bytes(bits));
    assert(codec.size(msg) == dccl::ceil_bits2bytes(head_bits) + dccl::ceil_bits2bytes(body_bits));

    std::string encoded;
    codec.encode(&encoded, msg);
    assert(encoded.size() == codec.size(msg));

    // only the final octet padding lies past size_bits
    dccl::Bitset encoded_bits;
    encoded_bits.from_byte_string(encoded);
    for (unsigned i = bits; i < encoded_bits.size(); ++i) assert(!encoded_bits[i]);
}

void check_bounds(const google::protobuf::Descriptor* desc, unsigned expected_min,
                  unsigned expected_max)
{
    std::cout << desc->name() << " min_size_bits: " << codec.min_size_bits(desc)
              << ", max_size_bits: " << codec.max_size_bits(desc) << std::endl;
    assert(codec.min_size_bits(desc) == expected_min);
    assert(codec.max_size_bits(desc) == expected_max);
    assert(codec.min_size(desc) == dccl::ceil_bits2bytes(expected_min));
    assert(codec.max_size(desc) == dccl::ceil_bits2bytes(expected_max));
}

int main(int /*argc*/, char* /*argv*/[])
{
    dccl::dlog.connect(dccl::logger::WARN_PLUS, &std::cerr);

    codec.load<WithId>();
    codec.load<HeadOnly>();
    codec.load<OmitId>();
    codec.load<RepeatedVarBytes>();
#if DCCL_HAS_LUA
    codec.load<Dynamic>();
#endif

    // head: 8 (ID) + 3; body: 5 + 1 (presence) [+ 10 (sub)]
    {
        WithId msg;
        msg.set_head_field(5);
        msg.set_body_field(17);
        check(msg, 11, 6, 16 + 6);

        msg.mutable_sub()->set_v(1000);
        check(msg, 11, 16, 16 + 16);

        check_bounds(WithId::descriptor(), 16 + 6, 16 + 16);
        assert(codec.max_size_bits<WithId>() == 32);
        assert(codec.min_size_bits<WithId>() == 22);
    }

    {
        HeadOnly msg;
        msg.set_head_field(3);
        check(msg, 11, 0, 11);
        check_bounds(HeadOnly::descriptor(), 11, 11);
    }

    // no head at all, so the body starts at bit 0
    {
        OmitId msg;
        msg.set_body_field(31);
        check(msg, 0, 6, 6);

        msg.mutable_sub()->set_v(1);
        check(msg, 0, 16, 16);

        check_bounds(OmitId::descriptor(), 6, 16);
    }

    // head: 8 (ID); body: 3 (repeat count) + 4 * n + 1 (presence) [+ 4 (length) + 8 * length]
    {
        RepeatedVarBytes msg;
        check(msg, 8, 4, 8 + 4);

        msg.add_r(1);
        msg.add_r(15);
        msg.add_r(7);
        check(msg, 8, 16, 8 + 16);

        msg.set_vb("abc");
        check(msg, 8, 16 + 4 + 24, 8 + 44);

        check_bounds(RepeatedVarBytes::descriptor(), 8 + 4, 8 + 3 + 20 + 1 + 4 + 80);
    }

#if DCCL_HAS_LUA
    // body: 2 (mode) [+ 8 (addr), only if mode >= 2]
    {
        Dynamic msg;
        msg.set_mode(1);
        msg.set_addr(200); // required by protobuf, but omitted on the wire
        check(msg, 0, 2, 2);

        msg.set_mode(2);
        check(msg, 0, 10, 10);
    }
#endif

    std::cout << "all tests passed" << std::endl;
}
