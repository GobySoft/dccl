// Copyright 2011-2023:
//   GobySoft, LLC (2013-)
//   Massachusetts Institute of Technology (2007-2014)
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
#include "field_codec.h"
#include "codec.h"

#include <sstream>

#include "dynamic_protobuf_manager.h"

using dccl::dlog;
using namespace dccl::logger;

namespace
{
// returns an empty string if decoded_default is usable for field, otherwise the reason it isn't
std::string decoded_default_error(const google::protobuf::FieldDescriptor* field,
                                  const dccl::DCCLFieldOptions& opts, int codec_version)
{
    using google::protobuf::FieldDescriptor;
    const auto& conditions = opts.dynamic_conditions();

    if (!conditions.has_omit_if() && !conditions.has_only_if())
        return "requires omit_if or only_if, as it only applies when the field is omitted";
    if (field->is_repeated())
        return "is not supported on repeated fields";
    if (field->containing_oneof())
        return "is not supported on oneof fields, as setting it would change the oneof case";
    // the v2 message codec doesn't evaluate omit_if or only_if
    if (codec_version < 3)
        return "requires codec_version 3 or newer";

    auto scratch = dccl::DynamicProtobufManager::new_protobuf_message(field->containing_type());
    if (!dccl::DynamicConditions::parse_decoded_default(field, scratch.get()))
        return "\"" + conditions.decoded_default() + "\" is not a valid text format value for " +
               std::string(field->type_name()) + " field";

    const auto* refl = scratch->GetReflection();
    // only the static bounds: dynamic min/max need a message to evaluate
    auto check_bounds = [&](double v) -> std::string
    {
        std::stringstream ss;
        if (opts.has_min() && v < opts.min())
            ss << "(" << conditions.decoded_default() << ") is less than min (" << opts.min()
               << ")";
        else if (opts.has_max() && v > opts.max())
            ss << "(" << conditions.decoded_default() << ") is greater than max (" << opts.max()
               << ")";
        return ss.str();
    };

    switch (field->cpp_type())
    {
        case FieldDescriptor::CPPTYPE_INT32: return check_bounds(refl->GetInt32(*scratch, field));
        case FieldDescriptor::CPPTYPE_INT64:
            return check_bounds(static_cast<double>(refl->GetInt64(*scratch, field)));
        case FieldDescriptor::CPPTYPE_UINT32: return check_bounds(refl->GetUInt32(*scratch, field));
        case FieldDescriptor::CPPTYPE_UINT64:
            return check_bounds(static_cast<double>(refl->GetUInt64(*scratch, field)));
        case FieldDescriptor::CPPTYPE_DOUBLE: return check_bounds(refl->GetDouble(*scratch, field));
        case FieldDescriptor::CPPTYPE_FLOAT: return check_bounds(refl->GetFloat(*scratch, field));
        case FieldDescriptor::CPPTYPE_STRING:
        {
            const auto length = refl->GetString(*scratch, field).size();
            if (opts.has_max_length() && length > opts.max_length())
                return "is longer (" + std::to_string(length) + ") than max_length (" +
                       std::to_string(opts.max_length()) + ")";
            if (opts.has_min_length() && length < opts.min_length())
                return "is shorter (" + std::to_string(length) + ") than min_length (" +
                       std::to_string(opts.min_length()) + ")";
            return "";
        }
        case FieldDescriptor::CPPTYPE_MESSAGE:
        {
            const auto& sub = refl->GetMessage(*scratch, field);
            if (!sub.IsInitialized())
                return "is missing required fields: " + sub.InitializationErrorString();
            return "";
        }
        // the parse already checks bool and enum values
        case FieldDescriptor::CPPTYPE_BOOL:
        case FieldDescriptor::CPPTYPE_ENUM: return "";
    }
    return "";
}
} // namespace

//
// FieldCodecBase public
//
dccl::FieldCodecBase::FieldCodecBase() = default;

void dccl::FieldCodecBase::base_encode(Bitset* bits, const google::protobuf::Message& field_value,
                                       MessagePart part, bool strict)
{
    BaseRAII scoped_globals(this, part, &field_value, strict);
    manager().codec_data().root_bits_ = bits;

    // we pass this through the FromProtoCppTypeBase to do dynamic_cast (RTTI) for
    // custom message codecs so that these codecs can be written in the derived class (not google::protobuf::Message)
    field_encode(bits,
                 manager().type_helper().find(field_value.GetDescriptor())->get_value(field_value),
                 nullptr);
}

void dccl::FieldCodecBase::field_encode(Bitset* bits, const dccl::any& field_value,
                                        const google::protobuf::FieldDescriptor* field)
{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    if (field)
        dlog.is(DEBUG2, ENCODE) && dlog << "Starting encode for field: " << field->DebugString()
                                        << std::flush;

    // Update root_bits_ to point to the current accumulation BEFORE field_pre_encode and
    // any_encode so that codecs like CRCCodec can access all bits encoded before this field
    // via root_bitset(). Save and restore to handle nested message encoding correctly.
    Bitset* prev_root_bits = manager().codec_data().root_bits_;
    manager().codec_data().root_bits_ = bits;

    dccl::any wire_value;
    field_pre_encode(&wire_value, field_value);

    Bitset new_bits;
    any_encode(&new_bits, wire_value);

    manager().codec_data().root_bits_ = prev_root_bits;

    disp_size(field, new_bits, msg_handler.field_size());
    bits->append(new_bits);

    if (field)
        dlog.is(DEBUG2, ENCODE) && dlog << "... produced these " << new_bits.size()
                                        << " bits: " << new_bits << std::endl;
}

void dccl::FieldCodecBase::field_encode_repeated(Bitset* bits,
                                                 const std::vector<dccl::any>& field_values,
                                                 const google::protobuf::FieldDescriptor* field)
{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    std::vector<dccl::any> wire_values;
    field_pre_encode_repeated(&wire_values, field_values);

    Bitset new_bits;
    any_encode_repeated(&new_bits, wire_values);
    disp_size(field, new_bits, msg_handler.field_size(), wire_values.size());
    bits->append(new_bits);
}

void dccl::FieldCodecBase::base_size(unsigned* bit_size, const google::protobuf::Message& msg,
                                     MessagePart part)
{
    BaseRAII scoped_globals(this, part, &msg);

    *bit_size = 0;

    field_size(bit_size, &msg, nullptr);
}

void dccl::FieldCodecBase::field_size(unsigned* bit_size, const dccl::any& field_value,
                                      const google::protobuf::FieldDescriptor* field)
{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    dccl::any wire_value;
    field_pre_encode(&wire_value, field_value);

    *bit_size += any_size(wire_value);
}

void dccl::FieldCodecBase::field_size_repeated(unsigned* bit_size,
                                               const std::vector<dccl::any>& field_values,
                                               const google::protobuf::FieldDescriptor* field)
{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    std::vector<dccl::any> wire_values;
    field_pre_encode_repeated(&wire_values, field_values);

    *bit_size += any_size_repeated(wire_values);
}

namespace
{
// Number of bits of the part that have been decoded already, that is, everything up to the field
// about to be decoded: the part as a whole less whatever is still buffered in the Bitsets it feeds.
std::ptrdiff_t decoded_offset(const dccl::Bitset& bits, const dccl::Bitset& part_bits)
{
    std::ptrdiff_t buffered = 0;
    for (const dccl::Bitset* b = &bits; b; b = b->parent()) buffered += b->size();

    return static_cast<std::ptrdiff_t>(part_bits.size()) - buffered;
}

// Brings decoded_bits_ up to the field about to be decoded, so that a codec like CRCCodec sees
// exactly the bits its preceding fields were encoded from. They are copied out of the snapshot
// taken in base_decode() rather than read back out of the Bitsets the fields decoded from, because
// codecs are free to shift or otherwise modify those while decoding.
void update_decoded_bits(dccl::internal::CodecData& codec_data, const dccl::Bitset& bits)
{
    const dccl::Bitset& part_bits = codec_data.part_bits_;
    dccl::Bitset& decoded = codec_data.decoded_bits_;

    auto offset = decoded_offset(bits, part_bits);
    if (offset < static_cast<std::ptrdiff_t>(decoded.size()) ||
        offset > static_cast<std::ptrdiff_t>(part_bits.size()))
        return;

    for (auto i = decoded.size(); i < static_cast<dccl::Bitset::size_type>(offset); ++i)
        decoded.push_back(part_bits[i]);
}

} // namespace

void dccl::FieldCodecBase::base_decode(Bitset* bits, google::protobuf::Message* field_value,
                                       MessagePart part)
{
    BaseRAII scoped_globals(this, part, field_value);
    // Reset the accumulated decoded bits and point root_bits_ to it so that codecs like
    // CRCCodec can access all bits decoded before their own field via root_bitset().
    // decoded_bits_ is populated incrementally by field_decode() for each field, using
    // part_bits_ as the reference copy of the part being decoded.
    manager().codec_data().decoded_bits_.clear();
    manager().codec_data().root_bits_ = &manager().codec_data().decoded_bits_;
    manager().codec_data().part_bits_ = *bits;
    dccl::any value(field_value);
    field_decode(bits, &value, nullptr);
}

void dccl::FieldCodecBase::field_decode(Bitset* bits, dccl::any* field_value,
                                        const google::protobuf::FieldDescriptor* field)
{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    if (!field_value)
        throw(Exception("Decode called with NULL dccl::any"));
    else if (!bits)
        throw(Exception("Decode called with NULL Bitset"));

    if (field)
        dlog.is(DEBUG2, DECODE) && dlog << "Starting decode for field: " << field->DebugString()
                                        << std::flush;

    if (root_message())
        dlog.is(DEBUG3, DECODE) && dlog << "Message thus far is: " << root_message()->DebugString()
                                        << std::flush;

    // Fields of the root message only: the bits of a field of an embedded message are accounted
    // for by the embedded message field as a whole.
    if (field && msg_handler.field_size() == 1)
        update_decoded_bits(manager().codec_data(), *bits);

    Bitset these_bits(bits);

    unsigned bits_to_transfer = 0;
    field_min_size(&bits_to_transfer, field);
    these_bits.get_more_bits(bits_to_transfer);

    if (field)
        dlog.is(DEBUG2, DECODE) && dlog << "... using these bits: " << these_bits << std::endl;

    dccl::any wire_value = *field_value;

    if (field)
    {
        // For field-level decodes: root_bits_ must point to decoded_bits_ (all bits decoded by
        // previous sibling fields) so that codecs like CRCCodec can verify their value.
        // Save and restore root_bits_ to handle nested message decoding correctly.
        Bitset* prev_root_bits = manager().codec_data().root_bits_;
        manager().codec_data().root_bits_ = &manager().codec_data().decoded_bits_;

        any_decode(&these_bits, &wire_value);
        field_post_decode(wire_value, field_value);

        manager().codec_data().root_bits_ = prev_root_bits;
    }
    else
    {
        // Message-level decode: don't add to decoded_bits_ (sub-field calls will do that).
        any_decode(&these_bits, &wire_value);
        field_post_decode(wire_value, field_value);
    }
}

void dccl::FieldCodecBase::field_decode_repeated(Bitset* bits, std::vector<dccl::any>* field_values,
                                                 const google::protobuf::FieldDescriptor* field)
{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    if (!field_values)
        throw(Exception("Decode called with NULL field_values"));
    else if (!bits)
        throw(Exception("Decode called with NULL Bitset"));

    if (field)
        dlog.is(DEBUG2, DECODE) &&
            dlog << "Starting repeated decode for field: " << field->DebugString() << std::endl;

    if (field && msg_handler.field_size() == 1)
        update_decoded_bits(manager().codec_data(), *bits);

    Bitset these_bits(bits);

    unsigned bits_to_transfer = 0;
    field_min_size(&bits_to_transfer, field);
    these_bits.get_more_bits(bits_to_transfer);

    dlog.is(DEBUG2, DECODE) && dlog << "using these " << these_bits.size()
                                    << " bits: " << these_bits << std::endl;

    Bitset* prev_root_bits = manager().codec_data().root_bits_;
    manager().codec_data().root_bits_ = &manager().codec_data().decoded_bits_;

    std::vector<dccl::any> wire_values = *field_values;
    any_decode_repeated(&these_bits, &wire_values);

    field_values->clear();
    field_post_decode_repeated(wire_values, field_values);

    manager().codec_data().root_bits_ = prev_root_bits;
}

void dccl::FieldCodecBase::base_max_size(unsigned* bit_size,
                                         const google::protobuf::Descriptor* desc, MessagePart part)
{
    BaseRAII scoped_globals(this, part, desc);
    *bit_size = 0;

    internal::MessageStack msg_handler(root_message(), message_data());
    if (desc)
        msg_handler.push(desc);
    else
        throw(Exception("Max Size called with NULL Descriptor"));

    field_max_size(bit_size, static_cast<google::protobuf::FieldDescriptor*>(nullptr));
}

void dccl::FieldCodecBase::field_max_size(unsigned* bit_size,
                                          const google::protobuf::FieldDescriptor* field)
{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    if (this_field())
        *bit_size += this_field()->is_repeated() ? max_size_repeated() : max_size();
    else
        *bit_size += max_size();
}

void dccl::FieldCodecBase::base_min_size(unsigned* bit_size,
                                         const google::protobuf::Descriptor* desc, MessagePart part)
{
    BaseRAII scoped_globals(this, part, desc);

    *bit_size = 0;

    internal::MessageStack msg_handler(root_message(), message_data());
    if (desc)
        msg_handler.push(desc);
    else
        throw(Exception("Min Size called with NULL Descriptor"));

    field_min_size(bit_size, static_cast<google::protobuf::FieldDescriptor*>(nullptr));
}

void dccl::FieldCodecBase::field_min_size(unsigned* bit_size,
                                          const google::protobuf::FieldDescriptor* field)

{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    if (this_field())
        *bit_size += this_field()->is_repeated() ? min_size_repeated() : min_size();
    else
        *bit_size += min_size();
}

void dccl::FieldCodecBase::base_validate(const google::protobuf::Descriptor* desc, MessagePart part)
{
    BaseRAII scoped_globals(this, part, desc);

    internal::MessageStack msg_handler(root_message(), message_data());
    if (desc)
        msg_handler.push(desc);
    else
        throw(Exception("Validate called with NULL Descriptor"));

    bool b = false;
    field_validate(&b, static_cast<google::protobuf::FieldDescriptor*>(nullptr));
}

void dccl::FieldCodecBase::field_validate(bool* /*b*/,
                                          const google::protobuf::FieldDescriptor* field)
{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    if (field && dccl_field_options().in_head() && variable_size())
        throw(Exception("Variable size codec used in header - header fields must be encoded with "
                        "fixed size codec."));

    if (field && dccl_field_options().in_head() && is_part_of_oneof(field))
        throw(Exception(
            "Oneof field used in header - oneof fields cannot be encoded in the header."));

    if (field && dccl_field_options().dynamic_conditions().has_decoded_default())
    {
        const std::string error =
            decoded_default_error(field, dccl_field_options(), codec_version());
        if (!error.empty())
            throw(Exception("(dccl.field).dynamic_conditions.decoded_default " + error + ": " +
                                field->DebugString(),
                            field->containing_type()));
    }

    validate();
}

void dccl::FieldCodecBase::base_info(std::ostream* os, const google::protobuf::Descriptor* desc,
                                     MessagePart part)
{
    BaseRAII scoped_globals(this, part, desc);

    internal::MessageStack msg_handler(root_message(), message_data());
    if (desc)
        msg_handler.push(desc);
    else
        throw(Exception("info called with NULL Descriptor"));

    field_info(os, static_cast<google::protobuf::FieldDescriptor*>(nullptr));
}

void dccl::FieldCodecBase::field_info(std::ostream* os,
                                      const google::protobuf::FieldDescriptor* field)
{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    std::stringstream ss;
    int depth = msg_handler.count();

    std::string name = ((this_field()) ? std::to_string(this_field()->number()) + ". " +
                                             std::string(this_field()->name())
                                       : std::string(this_descriptor()->full_name()));
    if (this_field() && this_field()->is_repeated())
        name += "[" +
                (dccl_field_options().has_min_repeat()
                     ? (std::to_string(dccl_field_options().min_repeat()) + "-")
                     : "") +
                std::to_string(dccl_field_options().max_repeat()) + "]";

    if (!this_field() || this_field()->type() == google::protobuf::FieldDescriptor::TYPE_MESSAGE)
        depth -= 1;

    const int spaces = 8;
    std::string indent =
        std::string(spaces * (depth) + spaces / 2 * (field && is_part_of_oneof(field)),
                    ' '); // Add 4 spaces of indentation for fields belonging to oneofs

    const int full_width = 40;

    bool is_zero_size = false;

    std::stringstream range;
    if (variable_size())
    {
        unsigned max_sz = 0, min_sz = 0;
        field_max_size(&max_sz, field);
        field_min_size(&min_sz, field);
        if (!max_sz)
            is_zero_size = true;
        range << min_sz << "-" << max_sz;
    }
    else
    {
        unsigned sz = 0;
        field_max_size(&sz, field);
        if (!sz)
            is_zero_size = true;
        range << sz;
    }

    int width = this_field() ? full_width - name.size() : full_width - name.size() + spaces;
    ss << indent << name << std::setfill('.') << std::setw(std::max(1, width)) << range.str()
       << " {"
       << (this_field() ? manager()
                              .find(this_field(), codec_version(), has_codec_group(), codec_group())
                              ->name()
                        : manager().find(manager().codec_data().root_descriptor_)->name())
       << "}";

    if (!is_zero_size)
        *os << ss.str() << "\n";

    std::string specific_info = info();
    if (!specific_info.empty())
        *os << specific_info;
}

void dccl::FieldCodecBase::base_hash(std::size_t* hash, const google::protobuf::Descriptor* desc,
                                     MessagePart part)
{
    BaseRAII scoped_globals(this, part, desc);

    internal::MessageStack msg_handler(root_message(), message_data());
    if (desc)
        msg_handler.push(desc);
    else
        throw(Exception("Hash called with NULL Descriptor"));

    field_hash(hash, static_cast<google::protobuf::FieldDescriptor*>(nullptr));
}

void dccl::FieldCodecBase::field_hash(std::size_t* hash_value,
                                      const google::protobuf::FieldDescriptor* field)
{
    internal::MessageStack msg_handler(root_message(), message_data(), field);

    if (field && dccl_field_options().in_head() && variable_size())
        throw(Exception("Variable size codec used in header - header fields must be encoded with "
                        "fixed size codec."));

    if (field && dccl_field_options().in_head() && is_part_of_oneof(field))
        throw(Exception(
            "Oneof field used in header - oneof fields cannot be encoded in the header."));

    if (this_field())
    {
        google::protobuf::FieldDescriptorProto field_to_hash;
        this_field()->CopyTo(&field_to_hash);

        // name doesn't affect encoding
        field_to_hash.clear_name();
        // we will handle dccl options separately, non-dccl options don't affect encoding
        field_to_hash.clear_options();
        field_to_hash.clear_type_name();
        field_to_hash.clear_default_value();

        dccl::DCCLFieldOptions dccl_opts = dccl_field_options();

        hash_combine(*hash_value, field_to_hash.DebugString());
        hash_combine(*hash_value, dccl_opts.DebugString());
    }
    else
    {
        // root level message
        dccl::DCCLMessageOptions dccl_opts = this_descriptor()->options().GetExtension(dccl::msg);
        dccl_opts.clear_max_bytes();          // max bytes doesn't affect encoding
        dccl_opts.clear_dynamic_conditions(); // dynamic conditions don't affect wire format

        hash_combine(*hash_value, dccl_opts.DebugString());
    }

    hash_combine(*hash_value, hash());
}

std::string dccl::FieldCodecBase::codec_group(const google::protobuf::Descriptor* desc)
{
    if (desc->options().GetExtension(dccl::msg).has_codec_group())
        return desc->options().GetExtension(dccl::msg).codec_group();
    else
        return Codec::default_codec_name(desc->options().GetExtension(dccl::msg).codec_version());
}

//
// FieldCodecBase protected
//

std::string dccl::FieldCodecBase::info() { return std::string(); }

void dccl::FieldCodecBase::any_encode_repeated(dccl::Bitset* bits,
                                               const std::vector<dccl::any>& wire_values)
{
    // out_bits = [field_values[2]][field_values[1]][field_values[0]]

    const unsigned max_repeat_size = max_repeat();
    unsigned wire_vector_size = max_repeat_size;

    if (wire_values.size() > wire_vector_size && strict())
        throw(
            dccl::OutOfRangeException(std::string("Repeated size exceeds max_repeat for field: ") +
                                          FieldCodecBase::this_field()->DebugString(),
                                      this->this_field(), this->this_descriptor()));

    if (wire_values.size() < dccl_field_options().min_repeat() && strict())
        throw(dccl::OutOfRangeException(
            std::string("Repeated size is less than min_repeat for field: ") +
                FieldCodecBase::this_field()->DebugString(),
            this->this_field(), this->this_descriptor()));

    // for DCCL3 and beyond, add a prefix numeric field giving the vector size (rather than always going to max_repeat)
    if (codec_version() > 2)
    {
        wire_vector_size =
            std::min(static_cast<int>(max_repeat_size), static_cast<int>(wire_values.size()));

        wire_vector_size = std::max(static_cast<int>(dccl_field_options().min_repeat()),
                                    static_cast<int>(wire_vector_size));

        Bitset size_bits(
            repeated_vector_field_size(dccl_field_options().min_repeat(), max_repeat_size),
            wire_vector_size - dccl_field_options().min_repeat());
        bits->append(size_bits);

        dlog.is(DEBUG2, ENCODE) && dlog << "repeated size field ... produced these "
                                        << size_bits.size() << " bits: " << size_bits << std::endl;
    }

    internal::MessageStack msg_handler(root_message(), message_data(), this->this_field());
    for (unsigned i = 0, n = wire_vector_size; i < n; ++i)
    {
        msg_handler.update_index(root_message(), this->this_field(), i);

        DynamicConditions& dc = this->dynamic_conditions(this->this_field());
        dc.set_repeated_index(i);
        if (dc.has_omit_if())
        {
            dc.regenerate(this_message(), root_message(), i);
            if (dc.omit())
                continue;
        }

        Bitset new_bits;
        if (i < wire_values.size())
            any_encode(&new_bits, wire_values[i]);
        else
            any_encode(&new_bits, dccl::any());
        bits->append(new_bits);
    }
}

void dccl::FieldCodecBase::any_decode_repeated(Bitset* repeated_bits,
                                               std::vector<dccl::any>* wire_values)
{
    const unsigned max_repeat_size = max_repeat();
    unsigned wire_vector_size = max_repeat_size;
    if (codec_version() > 2)
    {
        Bitset size_bits(repeated_bits);
        size_bits.get_more_bits(
            repeated_vector_field_size(dccl_field_options().min_repeat(), max_repeat_size));

        wire_vector_size = size_bits.to_ulong() + dccl_field_options().min_repeat();
    }

    wire_values->resize(wire_vector_size);

    internal::MessageStack msg_handler(root_message(), message_data(), this->this_field());
    for (unsigned i = 0, n = wire_vector_size; i < n; ++i)
    {
        msg_handler.update_index(root_message(), this->this_field(), i);

        DynamicConditions& dc = this->dynamic_conditions(this->this_field());
        dc.set_repeated_index(i);
        if (dc.has_omit_if())
        {
            dc.regenerate(this_message(), root_message(), i);
            if (dc.omit())
                continue;
        }

        Bitset these_bits(repeated_bits);
        these_bits.get_more_bits(min_size());
        any_decode(&these_bits, &(*wire_values)[i]);
    }
}

unsigned dccl::FieldCodecBase::any_size_repeated(const std::vector<dccl::any>& wire_values)
{
    unsigned out = 0;
    const unsigned max_repeat_size = max_repeat();
    unsigned wire_vector_size = max_repeat_size;

    if (codec_version() > 2)
    {
        wire_vector_size =
            std::min(static_cast<int>(max_repeat_size), static_cast<int>(wire_values.size()));
        out += repeated_vector_field_size(dccl_field_options().min_repeat(), max_repeat_size);
    }

    internal::MessageStack msg_handler(root_message(), message_data(), this->this_field());
    for (unsigned i = 0, n = wire_vector_size; i < n; ++i)
    {
        msg_handler.update_index(root_message(), this->this_field(), i);
        DynamicConditions& dc = this->dynamic_conditions(this->this_field());
        dc.set_repeated_index(i);
        if (dc.has_omit_if())
        {
            dc.regenerate(this_message(), root_message(), i);
            if (dc.omit())
                continue;
        }

        if (i < wire_values.size())
            out += any_size(wire_values[i]);
        else
            out += any_size(dccl::any());
    }
    return out;
}

void dccl::FieldCodecBase::check_repeat_settings() const
{
    if (!dccl_field_options().has_max_repeat())
        throw(Exception("Missing (dccl.field).max_repeat option on `repeated` field: " +
                            this_field()->DebugString(),
                        this->this_descriptor()));
    else if (dccl_field_options().max_repeat() < 1)
        throw(Exception("(dccl.field).max_repeat must not be less than 1: " +
                            this_field()->DebugString(),
                        this->this_descriptor()));
    else if (dccl_field_options().max_repeat() < dccl_field_options().min_repeat())
        throw(Exception("(dccl.field).max_repeat must not be less than (dccl.field).min_repeat: " +
                            this_field()->DebugString(),
                        this->this_descriptor()));
}

unsigned dccl::FieldCodecBase::max_repeat()
{
    const unsigned static_max = dccl_field_options().max_repeat();
    DynamicConditions& dc = dynamic_conditions(this_field());
    if (dc.has_max_repeat())
    {
        dc.regenerate(this_message(), root_message());
        // don't let dynamic conditions breach static bounds
        double v = std::min(dc.max_repeat(), static_cast<double>(static_max));
        v = std::max(v, static_cast<double>(dccl_field_options().min_repeat()));
        return static_cast<unsigned>(v);
    }
    else
    {
        return static_max;
    }
}

unsigned dccl::FieldCodecBase::max_size_repeated()
{
    check_repeat_settings();

    // the v2 message codec doesn't defer min_size() for dynamic conditions, so the decoder
    // would read the size of the repeated field before it can evaluate the condition
    if (codec_version() < 3 && dynamic_conditions(this_field()).has_max_repeat())
        throw(Exception("(dccl.field).dynamic_conditions.max_repeat requires codec_version 3 or "
                        "newer: " +
                            this_field()->DebugString(),
                        this->this_descriptor()));

    // static max_repeat, not max_repeat(): this is the worst case checked against max_bytes
    if (codec_version() > 2)
        return repeated_vector_field_size(dccl_field_options().min_repeat(),
                                          dccl_field_options().max_repeat()) +
               max_size() * dccl_field_options().max_repeat();
    else
        return max_size() * dccl_field_options().max_repeat();
}

unsigned dccl::FieldCodecBase::min_size_repeated()
{
    check_repeat_settings();

    if (codec_version() > 2)
        return repeated_vector_field_size(dccl_field_options().min_repeat(), max_repeat()) +
               min_size() * dccl_field_options().min_repeat();

    else
        return min_size() * dccl_field_options().max_repeat();
}

void dccl::FieldCodecBase::any_pre_encode_repeated(std::vector<dccl::any>* wire_values,
                                                   const std::vector<dccl::any>& field_values)
{
    for (const auto& field_value : field_values)
    {
        dccl::any wire_value;
        any_pre_encode(&wire_value, field_value);
        wire_values->push_back(wire_value);
    }
}
void dccl::FieldCodecBase::any_post_decode_repeated(const std::vector<dccl::any>& wire_values,
                                                    std::vector<dccl::any>* field_values)
{
    for (const auto& wire_value : wire_values)
    {
        dccl::any field_value;
        any_post_decode(wire_value, &field_value);
        field_values->push_back(field_value);
    }
}

//
// FieldCodecBase private
//

void dccl::FieldCodecBase::disp_size(const google::protobuf::FieldDescriptor* field,
                                     const Bitset& new_bits, int depth, int vector_size /* = -1 */)
{
    if (!root_descriptor())
        return;

    if (dlog.check(DEBUG2))
    {
        std::string name =
            ((field) ? std::string(field->name()) : std::string(root_descriptor()->full_name()));
        if (vector_size >= 0)
            name += "[" + std::to_string(vector_size) + "]";

        dlog.is(DEBUG2, SIZE) && dlog << std::string(depth, '|') << name << std::setfill('.')
                                      << std::setw(40 - name.size() - depth) << new_bits.size()
                                      << std::endl;

        if (!field)
            dlog.is(DEBUG2, SIZE) && dlog << std::endl;
    }
}

std::ostream& dccl::operator<<(std::ostream& os, const dccl::FieldCodecBase& field_codec)
{
    using google::protobuf::FieldDescriptor;
    return os << "[FieldCodec '" << field_codec.name() << "']: field type: "
              << field_codec.manager().type_helper().find(field_codec.field_type())->as_str()
              << " ("
              << field_codec.manager()
                     .type_helper()
                     .find(FieldDescriptor::TypeToCppType(field_codec.field_type()))
                     ->as_str()
              << ") | wire type: "
              << field_codec.manager().type_helper().find(field_codec.wire_type())->as_str();
}

const google::protobuf::FieldDescriptor* dccl::FieldCodecBase::this_field() const
{
    return message_data().top_field();
}

const google::protobuf::Descriptor* dccl::FieldCodecBase::this_descriptor() const
{
    return message_data().top_descriptor();
}

const google::protobuf::Message* dccl::FieldCodecBase::this_message()
{
    return message_data().top_message();
}

const google::protobuf::Message* dccl::FieldCodecBase::root_message()
{
    return manager().codec_data().root_message_;
}

const google::protobuf::Descriptor* dccl::FieldCodecBase::root_descriptor() const
{
    return manager().codec_data().root_descriptor_;
}

const dccl::Bitset* dccl::FieldCodecBase::root_bitset() const
{
    return manager().codec_data().root_bits_;
}

dccl::internal::MessageStackData& dccl::FieldCodecBase::message_data()
{
    return manager().codec_data().message_data_;
}

const dccl::internal::MessageStackData& dccl::FieldCodecBase::message_data() const
{
    return manager().codec_data().message_data_;
}
bool dccl::FieldCodecBase::has_codec_group()
{
    const google::protobuf::Descriptor* root_desc = root_descriptor();
    if (root_desc)
    {
        return root_desc->options().GetExtension(dccl::msg).has_codec_group() ||
               root_desc->options().GetExtension(dccl::msg).has_codec_version();
    }
    else
        return false;
}

dccl::MessagePart dccl::FieldCodecBase::part() { return manager().codec_data().part_; }

bool dccl::FieldCodecBase::strict() { return manager().codec_data().strict_; }

int dccl::FieldCodecBase::codec_version()
{
    return root_descriptor()->options().GetExtension(dccl::msg).codec_version();
}

std::string dccl::FieldCodecBase::codec_group() { return codec_group(root_descriptor()); }

dccl::DynamicConditions&
dccl::FieldCodecBase::dynamic_conditions(const google::protobuf::FieldDescriptor* field)
{
    manager().codec_data().dynamic_conditions_.set_field(field);
    return manager().codec_data().dynamic_conditions_;
}

dccl::FieldCodecBase::BaseRAII::BaseRAII(FieldCodecBase* field_codec, MessagePart part,
                                         const google::protobuf::Descriptor* root_descriptor,
                                         bool strict)
    : field_codec_(field_codec)

{
    field_codec_->manager().codec_data().part_ = part;
    field_codec_->manager().codec_data().strict_ = strict;
    field_codec_->manager().codec_data().root_message_ = nullptr;
    field_codec_->manager().codec_data().root_descriptor_ = root_descriptor;
}
dccl::FieldCodecBase::BaseRAII::BaseRAII(FieldCodecBase* field_codec, MessagePart part,
                                         const google::protobuf::Message* root_message, bool strict)
    : field_codec_(field_codec)

{
    field_codec_->manager().codec_data().part_ = part;
    field_codec_->manager().codec_data().strict_ = strict;
    field_codec_->manager().codec_data().root_message_ = root_message;
    field_codec_->manager().codec_data().root_descriptor_ = root_message->GetDescriptor();
}
dccl::FieldCodecBase::BaseRAII::~BaseRAII()
{
    field_codec_->manager().codec_data().part_ = dccl::UNKNOWN;
    field_codec_->manager().codec_data().strict_ = false;
    field_codec_->manager().codec_data().root_message_ = nullptr;
    field_codec_->manager().codec_data().root_descriptor_ = nullptr;
    field_codec_->manager().codec_data().root_bits_ = nullptr;
    field_codec_->manager().codec_data().decoded_bits_.clear();
    field_codec_->manager().codec_data().part_bits_.clear();
}
