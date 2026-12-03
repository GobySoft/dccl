# so we can run this in the Debian package build environment
set(CMAKE_SKIP_RPATH OFF)

add_subdirectory(dccl_all_fields)
add_subdirectory(dccl_codec_api)
add_subdirectory(dccl_custom_message)
add_subdirectory(dccl_header)
add_subdirectory(dccl_repeated)
add_subdirectory(dccl_default_id)
add_subdirectory(dccl_required_optional)
add_subdirectory(dccl_var_bytes)
add_subdirectory(dccl_static_methods)
add_subdirectory(dccl_custom_id)
add_subdirectory(dccl_user_specified_id)
add_subdirectory(dccl_numeric_bounds)
add_subdirectory(dccl_codec_group)
add_subdirectory(dccl_message_fix)
add_subdirectory(dccl_oneof)
add_subdirectory(dccl_strict)
add_subdirectory(dccl_packed_enum)
add_subdirectory(dccl_dynamic_protobuf)
add_subdirectory(dccl_presence)
add_subdirectory(dccl_resolution)
add_subdirectory(dccl_min_repeat)
add_subdirectory(dccl_min_length)
add_subdirectory(dccl_hash)
add_subdirectory(dccl_crc)

if(enable_cryptography)
  add_subdirectory(dccl_crypto)
endif()

add_subdirectory(dccl_omit_id)
add_subdirectory(dccl_size_bits)
add_subdirectory(dccl_float_precision)
add_subdirectory(dccl_recursive_header)

if(${protobuf_VERSION} VERSION_GREATER 3.14.0) 
  add_subdirectory(dccl_proto3)
endif()
  
if(enable_units)
  add_subdirectory(dccl_units)
endif()

if(enable_udunits)
  add_subdirectory(dccl_udunits_special_units)
endif()

if(enable_units AND enable_udunits)
  add_subdirectory(dccl_udunits_boost)
endif()

if(enable_udunits_runtime)
  add_subdirectory(dccl_udunits_runtime)
endif()

add_subdirectory(dccl_load_file)

if(UNIX AND TARGET protoc-gen-dccl)
  add_subdirectory(pb_plugin)
endif()

if(build_ccl)
  add_subdirectory(dccl_ccl)
  add_subdirectory(ccl_whoi_util)
endif()

if(build_arithmetic)
  add_subdirectory(dccl_arithmetic)
  if(enable_thread_safety)
    add_subdirectory(dccl_multithread)
  endif()
endif()

if(build_native_protobuf)
  add_subdirectory(dccl_native_protobuf) 
endif()

add_subdirectory(dccl_v4_all_fields)
add_subdirectory(dccl_v3_all_fields)
add_subdirectory(dccl_v2_all_fields)
add_subdirectory(dccl_v2_header)

add_subdirectory(bitset1)

add_subdirectory(base64_1)

add_subdirectory(logger1)
add_subdirectory(round1)
add_subdirectory(numeric1)

# exercise the command line applications themselves
if(build_apps AND UNIX)
  add_subdirectory(dccl_tool)
  add_subdirectory(analyze_dccl)
endif()

if(enable_lua)
  add_subdirectory(dccl_dynamic_conditions)
  add_subdirectory(dccl_dynamic_conditions_max_bytes)
  add_subdirectory(dccl_dynamic_conditions_max_repeat)
  add_subdirectory(dccl_dynamic_conditions_decoded_default)
endif()

add_subdirectory(python)
