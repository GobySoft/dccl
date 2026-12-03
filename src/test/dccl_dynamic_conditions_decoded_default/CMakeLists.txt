foreach(DCCL_CODEC_VERSION 3 4 5)
  configure_file(test.proto.in ${CMAKE_CURRENT_SOURCE_DIR}/test${DCCL_CODEC_VERSION}.proto)
  configure_file(test.proto.in ${dccl_INC_DIR}/dccl/test/dccl_dynamic_conditions_decoded_default/test${DCCL_CODEC_VERSION}.proto)
  protobuf_generate_cpp_dccl(PROTO_SRCS PROTO_HDRS test${DCCL_CODEC_VERSION}.proto)

  set(TEST_NAME dccl_test_dynamic_conditions_decoded_default_v${DCCL_CODEC_VERSION})
  add_executable(${TEST_NAME} test.cpp ${PROTO_SRCS} ${PROTO_HDRS})
  target_link_libraries(${TEST_NAME} dccl)
  target_compile_definitions(${TEST_NAME} PRIVATE -DCODEC_VERSION=${DCCL_CODEC_VERSION})

  add_test(${TEST_NAME} ${dccl_BIN_DIR}/${TEST_NAME})
endforeach()
