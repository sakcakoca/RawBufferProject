#include <array>
#include <cstddef>
#include <format>
#include <sstream>
#include <ostream>

#include <gtest/gtest.h>

#include <rawbuffer/rawbuffer.hpp>

namespace
{
    /// @brief Verifies the hexadecimal representation written to a stream.
    TEST(RawBufferFormattingTest, StreamsBuffer)
    {
        constexpr std::array data{std::byte{0x01}, std::byte{0xAB}};
        const RawBuffer rawBuffer(data);

        std::ostringstream output;
        output << rawBuffer;

        EXPECT_EQ(output.str(), "0x01\t0xAB\t\n");
    }

    /// @brief Verifies streaming an empty buffer writes a newline and returns the stream.
    TEST(RawBufferFormattingTest, StreamsEmptyBuffer)
    {
        const RawBuffer rawBuffer;
        std::ostringstream output;

        const std::ostream& returnedStream = output << rawBuffer;

        EXPECT_EQ(output.str(), "\n");
        EXPECT_EQ(&returnedStream, static_cast<std::ostream*>(&output));
    }

    /// @brief Verifies string conversion with and without a header.
    TEST(RawBufferFormattingTest, ConvertsBufferToString)
    {
        constexpr std::array data{std::byte{0x01}, std::byte{0xAB}};
        const RawBuffer rawBuffer(data);

        EXPECT_EQ(to_string(rawBuffer, "Header"), "Header:\n0x01\t0xAB\t\n");
        EXPECT_EQ(to_string(rawBuffer), "0x01\t0xAB\t\n");
    }

    /// @brief Verifies string conversion of an empty buffer without a header.
    TEST(RawBufferFormattingTest, ConvertsEmptyBufferToStringWithoutHeader)
    {
        const RawBuffer rawBuffer;

        EXPECT_EQ(to_string(rawBuffer), "\n");
    }

    /// @brief Verifies formatting a buffer with std::format.
    TEST(RawBufferFormattingTest, FormatsBufferWithStdFormat)
    {
        constexpr std::array data{std::byte{0x01}, std::byte{0xAB}};
        const RawBuffer rawBuffer(data);

        EXPECT_EQ(std::format("{}", rawBuffer), "0x01\t0xAB\t\n");
    }

    /// @brief Verifies that formatting rejects a non-empty runtime format specifier.
    TEST(RawBufferFormattingTest, RejectsUnsupportedFormatSpecifier)
    {
        const RawBuffer rawBuffer;

        EXPECT_THROW(
            static_cast<void>(std::vformat("{:x}", std::make_format_args(rawBuffer))),
            std::format_error);
    }
} // namespace
