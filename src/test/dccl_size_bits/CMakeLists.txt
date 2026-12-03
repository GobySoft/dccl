foreach(DCCL_CODEC_VERSION 4 5)
  configure_file(test.proto.in ${CMAKE_CURRENT_SOURCE_DIR}/test${DCCL_CODEC_VERSION}.proto)
  configure_file(test.proto.in ${dccl_INC_DIR}/dccl/test/dccl_size_bits/test${DCCL_CODEC_VERSION}.proto)
  protobuf_generate_cpp_dccl(PROTO_SRCS PROTO_HDRS test${DCCL_CODEC_VERSION}.proto)

  add_executable(dccl_test_size_bits_v${DCCL_CODEC_VERSION} test.cpp ${PROTO_SRCS} ${PROTO_HDRS})
  target_link_libraries(dccl_test_size_bits_v${DCCL_CODEC_VERSION} dccl)
  target_compile_definitions(dccl_test_size_bits_v${DCCL_CODEC_VERSION} PRIVATE -DCODEC_VERSION=${DCCL_CODEC_VERSION})

  add_test(dccl_test_size_bits_v${DCCL_CODEC_VERSION} ${dccl_BIN_DIR}/dccl_test_size_bits_v${DCCL_CODEC_VERSION})
endforeach()
