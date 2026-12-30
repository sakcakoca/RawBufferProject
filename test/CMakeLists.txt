# RawBuffer test target.

# Find Google Test package
find_package(GTest REQUIRED COMPONENTS gtest gmock gtest_main gmock_main)

# Tests need to be added as executables first
set(TEST_EXECUTABLE_NAME "RawbufferTest")
add_executable(${TEST_EXECUTABLE_NAME}
  rawbuffer_input_test.cpp
  rawbuffer_operations_test.cpp
  rawbuffer_format_test.cpp
)

# Link to the header-only library and GoogleTest (gMock provides the matchers)
target_link_libraries(${TEST_EXECUTABLE_NAME} PRIVATE rawbuffer::rawbuffer GTest::gmock GTest::gtest_main project_warnings)

include(GoogleTest)
gtest_discover_tests(
  ${TEST_EXECUTABLE_NAME}
  DISCOVERY_MODE PRE_TEST
  DISCOVERY_TIMEOUT 60
)
