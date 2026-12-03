// Copyright 2022-2023:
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
#ifndef DCCLDYNAMICCONDITIONALS20220214H
#define DCCLDYNAMICCONDITIONALS20220214H

#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>

#include "dccl/def.h"
#include "option_extensions.pb.h"

namespace sol
{
class state;
}

namespace dccl
{
class DynamicConditions
{
  public:
    DynamicConditions();
    ~DynamicConditions();

    void set_field(const google::protobuf::FieldDescriptor* field_desc)
    {
        field_desc_ = field_desc;
    }

    void set_descriptor(const google::protobuf::Descriptor* msg_desc) { msg_desc_ = msg_desc; }

    void set_repeated_index(int index) { index_ = index; }

    void regenerate(const google::protobuf::Message* this_msg,
                    const google::protobuf::Message* root_msg, int repeated_index = -1);

    const dccl::DCCLFieldOptions::Conditions& conditions();

    bool has_required_if() { return conditions().has_required_if() || conditions().has_only_if(); }
    bool has_omit_if() { return conditions().has_omit_if() || conditions().has_only_if(); }
    bool has_only_if() { return conditions().has_only_if(); }
    bool has_min() { return conditions().has_min(); }
    bool has_max() { return conditions().has_max(); }
    bool has_max_repeat() { return conditions().has_max_repeat(); }
    bool has_decoded_default() { return conditions().has_decoded_default(); }

    // message-level dynamic conditions
    bool has_max_bytes();

    bool required();
    bool omit();

    // required if true, omit if false
    bool only();
    double min();
    double max();
    double max_repeat();

    // message-level: returns the dynamic max_bytes limit
    uint32_t max_bytes();

    // set this field in msg to decoded_default, for a field the conditions omitted from the wire
    void set_decoded_default(google::protobuf::Message* msg);

    // parse decoded_default for field_desc into msg, returning false on a parse error
    static bool parse_decoded_default(const google::protobuf::FieldDescriptor* field_desc,
                                      google::protobuf::Message* msg);

  private:
    std::string return_prefix(const std::string& script)
    {
        if (script.find("return") == std::string::npos)
            return "return " + script;
        else
            return script;
    }

    bool is_initialized() { return root_msg_ && this_msg_ && field_desc_; }
    bool is_message_initialized() { return root_msg_ && this_msg_ && msg_desc_; }
    const google::protobuf::FieldDescriptor* field_desc_{nullptr};
    const google::protobuf::Descriptor* msg_desc_{nullptr};
    const google::protobuf::Message* this_msg_{nullptr};
    const google::protobuf::Message* root_msg_{nullptr};
    int index_{0};

#if DCCL_HAS_LUA
    sol::state* lua_{nullptr};
#endif
};

} // namespace dccl

#endif
