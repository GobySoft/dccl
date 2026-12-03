# DCCL Interface Descriptor Language (IDL)

DCCL uses the Google Protocol Buffers (Protobuf) language to define messages. The DCCL IDL is defined as extensions to the Protobuf language message and field options to allow more compact encoding than is possible with the default Protobuf meta-data. You should familiarize yourself with basic Protobuf usage before reading the rest of this document: see [https://protobuf.dev/overview/](https://protobuf.dev/overview/).

An example DCCL message is as follows:

```protobuf
syntax = "proto2";
import "dccl/option_extensions.proto";

message NavigationReport {
  option (dccl.msg) = { codec_version: 5
                        id: 124
                        max_bytes: 32 };
  required double x = 1 [(dccl.field) = { min: -10000 max: 10000 precision: 1 }];
  required double y = 2 [(dccl.field) = { min: -10000 max: 10000 precision: 1 }];
  required double z = 3 [(dccl.field) = { min: -5000 max: 0 precision: 0 }];
  enum VehicleClass { AUV = 1; USV = 2; SHIP = 3; }
  optional VehicleClass veh_class = 4;
  optional bool battery_ok = 5;
}
```

In the above message, the snippet `option (dccl.msg) = { codec_version: 5 id: 124 max_bytes: 32 };` represents the **message** options extensions since they affect the design of the entire DCCL message (in this case "NavigationReport"). The **field** options affect a given field, e.g. `[(dccl.field) = { min: -10000 max: 10000 precision: 1 }];`

The full Protobuf definition of the DCCL extensions is given in option_extensions.proto (as messages DCCLFieldOptions and DCCLMessageOptions).

## DCCL options

The available DCCL options is given in the following Table 1:

### Table 1: Definition of the DCCL Interface Description Language

| Extension Name           | Extension Type | Explanation                                                                        | Applicable Fields | Symbol | Default      |
|--------------------------|----------------|------------------------------------------------------------------------------------|-------------------|--------|--------------|
| **Message Extensions** *[a]*   |           |                                         |                   |        |            |
| `(dccl.msg).id`          | int32          | Unique identifying integer for this message                                        |                   |        | -            |
| `(dccl.msg).omit_id`          | bool          | If true, omit (dccl.msg).id from the message definition and encoded message. This requires some other means of determining the message type at the receiver (useful when wrapping DCCL messages in another protocol or when using only a single DCCL type in a particular link). |                   |        | False           |
| `(dccl.msg).max_bytes`   | uint32         | Enforced upper bound for the encoded message length                                |                   |        | -            |
| `(dccl.msg).dynamic_conditions` | Conditions | Runtime max_bytes limit enforced during encoding using a Lua script based on message contents |                   |        | -            |
| `(dccl.msg).codec_version` | int32        | Default codec set to use (corresponds to DCCL major version)                       |                   |        | -            |
| `(dccl.msg).codec`       | string         | Name of the codec to use for encoding the base message.                            |                   |        | dccl.defaultN, where N is codec_version |
| `(dccl.msg).codec_group` | string         | Group of codecs to be used for encoding the fields.                                |                   |        | dccl.defaultN |
| `(dccl.msg).unit_system` | string         | Unit system to use for all fields in this message (unless explicitly specified in the field definition.)                                |                   |        | "si" |
| **Field Extensions (core)** *[b]*   |           |                                         |                   |        |           |
| `(dccl.field).precision` | int32          | Decimal digits to preserve; can be negative.                                       | double, float, (u)intN *[c]* (negative values of precision only)    | \f$p\f$    | 0            |
| `(dccl.field).resolution` | double          |Defines the spacing between encoded values (generalized alternative to *precision*)  | double, float, (u)intN |  \f$dx = 10^{-p}\f$    | 1            |
| `(dccl.field).min`       | double         | Minimum value that this field can contain (inclusive). Should be an exact multiple of \f$dx = 10^{-p}\f$     | (u)intN , double, float | \f$x_m\f$ | -  |
| `(dccl.field).max`       | double         | Maximum value that this field can contain (inclusive). Should be an exact multiple of \f$dx = 10^{-p}\f$                              | (u)intN, double, float | \f$x_M\f$ | -  |
| `(dccl.field).min_length`| uint32         | Minimum length (in bytes) that can be encoded. Reduces prefix-bit width for VarBytesCodec; pads shorter values in non-strict mode. | string, bytes     | \f$L_m\f$  | 0            |
| `(dccl.field).max_length`| uint32         | Maximum length (in bytes) that can be encoded                                      | string, bytes     | \f$L_M\f$  | -            |
| `(dccl.field).min_repeat`| uint32         | Minimum number of repeated values.                                                 | all _repeated_    | \f$r_m\f$  | -            |
| `(dccl.field).max_repeat`| uint32         | Maximum number of repeated values.                                                 | all _repeated_    | \f$r_M\f$  | -            |
| `(dccl.field).codec`     | string         | Codec to use for this field (if omitted, the default is used). | all | - | - |
| `(dccl.field).udunits`   | string    | Units of the field as a UDUNITS-2 string (suggested; see [DCCL Static Units](#dccl-static-units)) | (u)intN, double, float | - | - |
| `(dccl.field).units`     | Units     | Physical dimensions and units system information, using Boost Units                | (u)intN, double, float | - | - |
| `(dccl.field).dynamic_conditions`     | Conditions     | Runtime defined field inclusion or bounds using Lua scripts                                  | all | - | - |
| **Field Extensions (special purpose)** *[b]*   |           |                                         |                   |        |             |
| `(dccl.field).omit`      | bool           | Do not include field in encoded message                          | all               | -      | False        |
| `(dccl.field).in_head`      | bool           | If true, the field is included in the DCCL header (encoded after the DCCL ID but before the rest of the fields. Not encrypted when using encryption)                          | all               | -      | False        |
| `(dccl.field).packed_enum`     | bool     | If false, encode use enum assigned values, not enum index values (0-N in order of definition)                                  | enum | - | True |
| `(dccl.field).static_value`     | string     | Statically defined value for StaticCodec (codec = "dccl.static")                                 | all | - | - |
| `(dccl.field).num_days`     | uint32     |  Number of days to include in TimeCodec  (codec = "dccl.time") encoding (+/- 12 hours of validity for each day added.)                                 | double, (u)int64 | - | 1 |

- *[a]*: Extensions of `google.protobuf.MessageOptions`
- *[b]*: Extensions of `google.protobuf.FieldOptions`
- *[c]*: (u)intN refers to any of the integer types: int32, int64, uint32, uint64, sint32, sint64, fixed32, fixed64, sfixed32, sfixed64

### DCCL ID: (dccl.msg).id

The DCCL ID is used to uniquely identify a given message name without having to encode the name in the message (encoding a number is much cheaper than a string). To interoperate with other groups, please see [http://gobysoft.org/wiki/DcclIdTable](http://gobysoft.org/wiki/DcclIdTable). For private work, please use IDs 124-127 (one-byte) and 128-255 (two-byte). 

### DCCL Maximum bytes: (dccl.msg).max_bytes

This value is the maximum message size before you get an error from DCCL. This is a design tool to help ensure messages do not exceed a desired value, typically the path maximum transmission unit (MTU). Messages that do not take the actual max_bytes size are encoded only as the size they take up (i.e. they are not padded to max_bytes).

A runtime version of this constraint can be set with `(dccl.msg).dynamic_conditions.max_bytes` (see [DCCL Message Dynamic Conditions](#dccl-message-dynamic-conditions-dccl4)) to allow different byte limits to be enforced based on the contents of the message (e.g., choosing a tighter limit when the channel type is acoustic).

### DCCL Codec Version: (dccl.msg).codec_version

This option sets the default codec version (which is not wire-compatibility between Goby/DCCL 2, DCCL 3, and DCCL 4). This should always be set to "4" when you are able to use DCCL v4 for all nodes that deploy this message, or an earlier version if required (e.g., if one of the nodes has access only to DCCL3, use "3").

### Precision versus Resolution

DCCL numeric fields originally were only defined using *precision* which is a negative power of 10 to which the message should be rounded. For example, a precision of 2 will round the message the hundredths place (\f$10^{-2}\f$), and a precision of -1 will round to the tens place (\f$10^1\f$). 

Now DCCL also provides a more generalized and intuitive option *resolution* that can be used instead of *precision*. *Resolution* doesn't have to be a power of 10, so for example, a resolution of 0.25 would round to the closest quarter of a value, and a resolution of 30 would round to the nearest multiple of 30 (-30, 0, 30, 60, etc.). When using *resolution*, the *min* and *max* values must be a multiple of the resolution. For example, if *resolution* is 0.25, *min* could be -0.5, 0.75, etc. but not 0.33 or -0.12 (and similarly for *max*).

Use whichever definition you prefer, and keep in mind that when using precision this is exactly equivalent to setting resolution as \f$10^{-precision}\f$ (e.g., *precision* of 2 is a *resolution* of 0.01).

## DCCL Static Units {#dccl-static-units}

Since the DCCL field bounds (min, max, and precision) are often based off the physical origins of the data, it is important to define the units of measure of those fields. The DCCL IDL has support for defining the units of a numeric field's quantity. The units are interpreted by the DCCL plugin (_protoc-gen-dccl_) to the GPB compiler (_protoc_), which generates additional C++ methods for each field with units. The Debian package for the plugin is
```bash
sudo apt-get install dccl5-compiler
```

There are two halves to DCCL units: the *interface*, which is how the units are written in the `.proto` file, and the *runtime*, which is how C++ code reads and writes the field in units of its choosing. The suggested combination is:

- **Interface: [UDUNITS-2](https://docs.unidata.ucar.edu/udunits/current/) strings**, given with `(dccl.field).udunits`. These are the same unit strings used by netCDF and the CF conventions, they are readable by people and by tools in any language, and the plugin checks them when it runs, so a misspelled unit fails the build.
- **Runtime: [Boost Units](http://www.boost.org/doc/html/boost_units.html)**, through the `_with_units()` accessors and mutators that the plugin generates from the UDUNITS-2 string. These give full static (compiler-checked) "unit safety", and correct conversions between different units of the same dimensions (e.g., feet to meters).

For example, given

```
optional double x = 4
    [(dccl.field) = { udunits: "m" min: -10000 max: 10000 resolution: 1 }];
optional double speed = 6
    [(dccl.field) = { udunits: "knot" min: 0 max: 20 resolution: 0.1 }];
optional double heading = 7
    [(dccl.field) = { udunits: "degree" min: 0 max: 360 resolution: 0.1 }];
optional double water_temperature = 11
    [(dccl.field) = { udunits: "degC" min: -5 max: 40 resolution: 0.01 }];
```

the fields can be set and read in any units of the right dimension, while DCCL encodes the values in the units given in the `.proto` file:

```cpp
using namespace boost::units;
using Knot = metric::knot_base_unit::unit_type;
using NauticalMile = metric::nautical_mile_base_unit::unit_type;

AUVStatus status;
status.set_x_with_units(0.5 * NauticalMile());  // stored in m
status.set_speed_with_units(1.5 * si::meters_per_second);  // stored in knots
status.set_heading_with_units(pi / 2 * si::radians);  // stored in degrees
status.set_water_temperature_with_units(50 * absolute<fahrenheit::temperature>());  // stored in degC

quantity<Knot> speed_knots = status.speed_with_units<quantity<Knot>>();
quantity<degree::plane_angle> heading = status.heading_with_units<quantity<degree::plane_angle>>();
```

In this combination UDUNITS-2 is only needed by _protoc-gen-dccl_ when it runs: the generated code needs only the (header-only) Boost Units library, and libdccl does not need UDUNITS-2 at all. When building DCCL from source, install both (`sudo apt install libboost-dev libudunits2-dev`) and leave `enable_udunits_runtime` off.

The original Boost Units interface, `(dccl.field).units`, is still fully supported. See [DCCL Units](page04_units.md) for the details: the UDUNITS-2 strings that DCCL accepts, the generated code, `(dccl.field).units`, optional run-time conversion with UDUNITS-2, and the build options.

## DCCL Dynamic Conditions (DCCL4+)

Dynamic Conditions is a new feature in DCCL4 that allows for conditional encoding of the fields based on runtime conditions (values of other parts of the message). This feature allows you to omit a field, mark a field "required", or change the values of the min/max bounds (or the maximum number of repeated values) based on the value of one or more fields in the message.

### Field Level Dynamic Conditions

Each dynamic condition is a string that contains a script written in Lua ([https://www.lua.org/](https://www.lua.org/)) that is evaluated each time the message is encoded or decoded.

The available field level dynamic_conditions are:

- **required_if**: The Lua script must return a boolean value: true means the field is now required (overriding the optional or required value in the .proto file).
- **omit_if**: The Lua script must return a boolean value: true means the field is omitted from the encoded message.
- **only_if**: A commonly used combination of required_if and omit_if. If true, this is the same as required_if returning true. If false, this is the same as omit_if returning true.
- **min**: The Lua script must return a numeric value setting the new minimum value. Note that this cannot be less than the hardcoded (dccl.field).min value (if it is, (dccl.field).min is used instead).
- **max**: The Lua script must return a numeric value setting the new maximum value. Note that this cannot be greater than the hardcoded (dccl.field).max value (if it is, (dccl.field).max is used instead).
- **max_repeat**: For repeated fields, the Lua script must return a numeric value setting the new maximum number of repeated values. Note that this cannot be greater than the hardcoded (dccl.field).max_repeat value or less than (dccl.field).min_repeat (if it is, that bound is used instead). Requires codec_version 3 or newer. See [Example: repeated field length per channel](#example-repeated-field-length-per-channel).
- **decoded_default**: Not a script, but a value (in protobuf text format) that the decoder sets the field to when omit_if or only_if omits it. See [Decoded defaults for omitted fields](#decoded-defaults-for-omitted-fields).

### Special variables

Within the Lua script you are given access to some special variables set by DCCL:

- **this** (a Lua table acting as a struct) is the defined as the current contents of the innermost Message
- **root** (a Lua table) is the outermost message.
- **this_index** (a numeric, aka integer) is the index to the current repeated field element if this (sub)message is contained within a repeated field.

For example, given the following message:

```proto
import "dccl/option_extensions.proto";

message TestMsg
{
    option (dccl.msg) = {
        id: 2,
        max_bytes: 512,
        codec_version: 5
    };

    enum State
    {
        STATE_1 = 1;
        STATE_2 = 2;
        STATE_3 = 3;
    }

    required State state = 1;

    optional int32 a = 2 [(dccl.field) = {
        min: 0
        max: 200
        dynamic_conditions {
            required_if: "return this.state == 'STATE_1'"
            omit_if: "return this.state ~= 'STATE_1'"
        }
    }];
}
```

"this" and "root" refer to the contents of TestMsg.

However, given a different message:

```proto
import "dccl/option_extensions.proto";

message TestMsg
{
    option (dccl.msg) = {
        id: 2,
        max_bytes: 512,
        codec_version: 5
    };

    message Child
    {
        enum IncludeI
        {
            UNUSED = 0;
            YES = 1;
            NO = 2;
        }

        required IncludeI include_i = 1;
        optional int32 i = 2 [(dccl.field) = {
            min: 0
            max: 255
            dynamic_conditions { only_if: "return this.include_i == 'YES'" }

        }];
    }

    required Child child = 11;

}
```

Now within the context of field "i", "this" refers to Child, and "root" refers to TestMsg.

### Other notes

Since this is a common idiom and to reduce extra code, you can omit "return" if it is the first part of the Lua script. That is, these are identical:

```proto
dynamic_conditions { only_if: "return this.include_i == 'YES'" }
dynamic_conditions { only_if: "this.include_i == 'YES'" }
```

If your script doesn't begin with "return" you must put it in explicitly:

```proto
dynamic_conditions { omit_if: "a = 3; return a == this.field_c" }
```

The Lua Protobuf functionality uses this wonderful Github project: [https://github.com/starwing/lua-protobuf](https://github.com/starwing/lua-protobuf). Please reference the documentation in the event you need more details about the "this" or "root" tables, which are built using this library.

For more details, and an example usage, see the `dccl_dynamic_conditions` unit test.

### Decoded defaults for omitted fields

When omit_if or only_if omits a field, it takes no bits on the wire and is left unset in the decoded message. For a `required` field this leaves the decoded message uninitialized, and a protobuf `[default = ...]` doesn't help, since it only changes what the getter returns, not `has_<field>()`. Setting `decoded_default` makes the decoder set the field to that value instead, so the field can stay `required` and its sentinel value is explicit:

```proto
required uint32 routing_addressing = 6 [(dccl.field) = { min: 0 max: 3 }];
required uint32 link_destination = 7 [(dccl.field) = {
    min: 0
    max: 15
    dynamic_conditions {
        only_if: "this.routing_addressing >= 2"
        decoded_default: "0"
    }
}];
```

When `routing_addressing` is less than 2, `link_destination` is not sent, and the decoded message has `link_destination` set to 0 (`has_link_destination()` is true).

The value is written as the field would be in protobuf text format, as a string:

| Field type | Example |
|------------|---------|
| integer, floating point | `decoded_default: "-5"`, `decoded_default: "12.5"` |
| bool | `decoded_default: "true"` |
| enum | `decoded_default: "BROADCAST"` (by name) |
| string, bytes | `decoded_default: "\"none\""` (quoted, with C-style escapes such as `\\001`) |
| message | `decoded_default: "{ v: 42 }"` |

It is checked when the message is loaded: it must parse for the field's type, lie within the field's static (dccl.field).min and max (or min_length and max_length), be a valid enum value, and give a sub-message with all its required fields set. decoded_default requires omit_if or only_if, codec_version 3 or newer, and a singular field that isn't part of a oneof.

decoded_default only applies when the dynamic conditions omit the field: a message that is truncated or otherwise malformed still fails to decode.

**Conditions that read an omitted field**: the decoder evaluates later dynamic conditions against the message decoded so far, which now holds the decoded_default of an omitted field. The encoder evaluates them against the message you pass to it, which holds whatever value you set. If a later condition reads an omitted field, set that field to its decoded_default before encoding (or don't reference it), otherwise the encoder and decoder may disagree about which fields were sent.

### Message Level Dynamic Conditions

In addition to field-level dynamic conditions, a runtime byte-size limit can be applied at the **message level** using `(dccl.msg).dynamic_conditions.max_bytes`. This is useful when the same DCCL message definition must be transmitted over different channel types (e.g., WiFi, acoustic, Iridium) that have different maximum transmission unit (MTU) sizes.

The static `(dccl.msg).max_bytes` continues to serve as the **absolute upper bound** validated at `codec.load()` time (before any message is encoded). The dynamic `max_bytes` condition imposes an additional, stricter runtime constraint based on the message contents, evaluated during `codec.encode()`.

The available dynamic condition for messages is:

- **max_bytes**: The Lua script must return a numeric value that is the maximum allowed encoded message size in bytes. If the actual encoded size exceeds this value, encoding throws an exception.

### Example: fitting one message to several channels

The message-level `max_bytes` condition only *checks* the encoded size; it is the field-level conditions that actually make a message fit. Used together, a single message definition can be sent over channels with very different MTUs:

```proto
syntax = "proto2";
import "dccl/option_extensions.proto";

message ChannelMessage
{
    option (dccl.msg) = {
        id: 2,
        // worst case (WIFI, full length status) is 31 bytes: this is the bound
        // checked at load() time
        max_bytes: 32,
        codec_version: 5,
        dynamic_conditions: {
            // per-channel MTU, checked at encode() time
            max_bytes: "if this.channel == 'ACOUSTIC' then return 8 "
                       "elseif this.channel == 'IRIDIUM' then return 16 "
                       "else return 32 end"
        }
    };

    enum Channel { WIFI = 1; ACOUSTIC = 2; IRIDIUM = 3; }

    // must be declared before any field whose condition reads it
    required Channel channel = 1;

    // sent on every channel
    required int32 x = 2 [(dccl.field) = { min: -10000 max: 10000 }];
    required int32 y = 3 [(dccl.field) = { min: -10000 max: 10000 }];
    required int32 z = 4 [(dccl.field) = { min: -1000 max: 0 }];
    optional uint32 heading = 5 [(dccl.field) = { min: 0 max: 359 }];

    // attitude: dropped on the acoustic channel
    optional int32 pitch = 6 [(dccl.field) = {
        min: -90 max: 90
        dynamic_conditions { omit_if: "this.channel == 'ACOUSTIC'" }
    }];
    optional int32 roll = 7 [(dccl.field) = {
        min: -180 max: 180
        dynamic_conditions { omit_if: "this.channel == 'ACOUSTIC'" }
    }];

    // human-readable status: only worth the bytes on WiFi
    optional string status = 8 [(dccl.field) = {
        max_length: 20
        dynamic_conditions { omit_if: "this.channel == 'ACOUSTIC' or this.channel == 'IRIDIUM'" }
    }];
}
```

Encoding the same fully populated message (with a 19 character `status`) on each channel gives:

| `channel`  | fields encoded                      | encoded size | dynamic limit |
| ---------- | ----------------------------------- | ------------ | ------------- |
| `WIFI`     | all                                 | 30 bytes     | 32 bytes      |
| `ACOUSTIC` | `channel`, `x`, `y`, `z`, `heading` | 8 bytes      | 8 bytes       |
| `IRIDIUM`  | all but `status`                    | 10 bytes     | 16 bytes      |

A field omitted by `omit_if` costs zero bits, not even the presence bit that an `optional` field normally uses, so dropping `pitch` and `roll` is what takes the acoustic message from 10 bytes down to 8. On the receiving end `has_pitch()` and `has_roll()` return false. Nothing is transmitted to say which fields were dropped: the decoder re-evaluates the same conditions against the message it has decoded so far.

That last point implies an ordering rule: **a field read by a condition must be declared before the fields whose conditions read it** (declaration order in the .proto file, not field number). If `channel` were moved to the bottom of `ChannelMessage`, `this.channel` would be nil when the decoder reaches `pitch`, and decoding would fail or silently produce garbage.

`status` could equally be written as `only_if: "this.channel == 'WIFI'"`, but note the difference: `only_if` also makes the field *required* when the condition is true, so a WiFi message with no `status` set would encode an empty string (11 bytes here) rather than just a cleared presence bit (10 bytes).

Two size errors are worth distinguishing:

- The static `max_bytes` is checked against the worst case size *with every conditional field present* (the conditions are not evaluated at `load()` time). If it is too small, `codec.load()` throws, e.g. with `max_bytes: 30` above: `Actual maximum size of message (31B) exceeds allowed maximum (30B)`. This is a definition error, caught once at startup.
- The dynamic `max_bytes` is checked against the actual encoded size of one message. If that message is too big for its channel, `codec.encode()` throws, e.g. if the acoustic limit above were 7: `Encoded message size (8B) exceeds dynamic max_bytes limit (7B)`.

So the static `max_bytes` must cover the largest possible message, while the dynamic limits are free to be much smaller.

For more details, see the `dccl_dynamic_conditions_max_bytes` unit test.

### Example: repeated field length per channel

A repeated field can also be sized per channel with the field-level `max_repeat` condition:

```proto
message BehaviourList
{
    option (dccl.msg) = { id: 3, max_bytes: 4096, codec_version: 5 };

    enum Channel { WIFI = 1; ACOUSTIC = 2; IRIDIUM = 3; }
    required Channel channel = 1;

    message Behaviour
    {
        oneof behaviour
        {
            // Transit and Loiter are messages defined elsewhere
            Transit transit = 1;
            Loiter loiter = 2;
        }
    }

    repeated Behaviour behaviours = 2 [(dccl.field) = {
        // worst case, checked against max_bytes at load() time
        max_repeat: 500
        dynamic_conditions {
            max_repeat: "if this.channel == 'ACOUSTIC' then return 3 "
                        "elseif this.channel == 'IRIDIUM' then return 10 "
                        "else return 500 end"
        }
    }];
}
```

The dynamic value affects the encoding in two ways: an acoustic message can hold at most three behaviours (more is an exception in strict mode, otherwise the extras are dropped), and the size prefix DCCL puts in front of the repeated values only spans the dynamic range, so it is ceil(log2(3+1)) = 2 bits on the acoustic channel rather than ceil(log2(500+1)) = 9 bits.

As with the other conditions, the channel is not inferred: it must be sent in the message (declared before the repeated field) so that the decoder can evaluate the same condition and know how many values to read.

For more details, see the `dccl_dynamic_conditions_max_repeat` unit test.

## Using DCCL with Proto3

DCCL supports both `syntax = "proto2"` and `syntax = "proto3"` message definitions. [Proto3](https://protobuf.dev/programming-guides/proto3/) eliminates the `required` field label (all singular fields are optional by default), which affects how DCCL determines presence and encoding. This section covers the differences.

### Field Presence in Proto3

In proto3, singular scalar fields declared without the `optional` keyword have **no presence tracking** — the runtime cannot distinguish between a field that was explicitly set to its default value (e.g., `0`) and one that was never set. DCCL handles these fields by always reading and encoding their current value as if they were a proto2 `required` field. 

Fields declared with the proto3 `optional` keyword do have presence tracking and behave identically to proto2 `oneof` fields as [this is how they are implemented in Proto3](https://github.com/protocolbuffers/protobuf/blob/main/docs/implementing_proto3_presence.md). That is, these are encoded identically in DCCL:

```
syntax = "proto3";
message A { 
  optional int32 x = 1 [(dccl).field = { min: -100, max: 100 }];
  uint32 y = 2 [(dccl).field = { min: 0, max: 300 }];
}
```

```
syntax = "proto2";
message A { 
  oneof _x 
  {
     int32 x = 1 [(dccl).field = { min: -100, max: 100 }];
  }
  required uint32 y = 2 [(dccl).field = { min: 0, max: 300 }];
}
```

