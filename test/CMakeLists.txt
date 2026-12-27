# RawBuffer test target.

# Find Google Test package
find_package(GTest REQUIRED COMPONENTS gtest gmock gtest_main gmock_main)

# Tests need to be added as executables first
set(TEST_EXECUTABLE_NAME "RawbufferTest")
add_executable(${TEST_EXECUTABLE_NAME}
  rawbuffer_test.cpp
  rawbuffer_format_test.cpp
)

target_compile_features(${TEST_EXECUTABLE_NAME} PRIVATE cxx_std_23)

# Link to GoogleTest and add the public header directory
target_include_directories(${TEST_EXECUTABLE_NAME} PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(${TEST_EXECUTABLE_NAME} PRIVATE GTest::gtest GTest::gtest_main project_warnings)

include(GoogleTest)
gtest_discover_tests(
  ${TEST_EXECUTABLE_NAME}
  DISCOVERY_MODE PRE_TEST
  DISCOVERY_TIMEOUT 60
)
