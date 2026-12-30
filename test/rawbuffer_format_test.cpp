#include <array>
#include <concepts>
#include <cstddef>
#include <format>
#include <iterator>
#include <ostream>
#include <ranges>
#include <sstream>
#include <string>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <rawbuffer/rawbuffer.hpp>

namespace
{
    using ::testing::HasSubstr;
    using ::testing::Property;
    using ::testing::Throws;

    /// @brief Creates a buffer holding the given byte values.
    /// @param values The byte values, e.g. `bufferOf(0x01, 0xAB)`.
    /// @return A buffer containing the values in order.
    constexpr RawBuffer bufferOf(std::integral auto... values)
    {
        return RawBuffer(std::array{static_cast<std::byte>(values)...});
    }

    /// @brief Verifies the byte format: `0x` prefix, two uppercase hex digits, and a trailing tab.
    TEST(RawBufferFormat, WhenFormattedThenEachByteIsUppercaseHexWithPrefixAndTab)
    {
        EXPECT_EQ(std::format("{}", bufferOf(0x00, 0x0A, 0xAB, 0xFF)), "0x00\t0x0A\t0xAB\t0xFF\t");
    }

    /// @brief Verifies that formatting an empty buffer writes nothing.
    TEST(RawBufferFormat, GivenEmptyBufferWhenFormattedThenNothingIsWritten)
    {
        EXPECT_EQ(std::format("{}", RawBuffer{}), "");
    }

    /// @brief Verifies that a formatted buffer can be embedded in other text without a newline.
    TEST(RawBufferFormat, WhenEmbeddedInFormatStringThenNoNewlineIsAdded)
    {
        const RawBuffer buffer = bufferOf(0x01);

        EXPECT_EQ(std::format("[{}|{}]", buffer, buffer), "[0x01\t|0x01\t]");
    }

    /// @brief Verifies formatting to an arbitrary output iterator and computing the formatted size.
    TEST(RawBufferFormat, WhenFormattedToOutputIteratorThenSameTextIsWritten)
    {
        const RawBuffer buffer = bufferOf(0x01, 0xAB);
        std::vector<char> output;

        std::format_to(std::back_inserter(output), "{}", buffer);

        EXPECT_EQ(std::ranges::to<std::string>(output), "0x01\t0xAB\t");
        EXPECT_EQ(std::formatted_size("{}", buffer), output.size());
    }

    /// @brief Verifies that a non-empty format specification is rejected at run time.
    TEST(RawBufferFormat, WhenFormatSpecIsNotEmptyThenFormatErrorIsThrown)
    {
        const RawBuffer buffer;

        EXPECT_THAT([&] { return std::vformat("{:x}", std::make_format_args(buffer)); },
                    Throws<std::format_error>(Property(&std::format_error::what, HasSubstr("empty format spec"))));
    }

    /// @brief Verifies that parsing stops at the end of an empty specification range.
    /// std::format always passes a range ending in `}`; this covers the end-of-range case.
    TEST(RawBufferFormat, GivenEmptySpecRangeWhenParsedThenParsingStopsAtItsEnd)
    {
        std::formatter<RawBuffer> formatter;
        std::format_parse_context context{""};

        EXPECT_EQ(formatter.parse(context), context.end());
    }

    /// @brief Verifies that streaming writes the formatted bytes plus a newline and returns the stream.
    TEST(RawBufferFormat, WhenStreamedThenFormattedBytesAndNewlineAreWritten)
    {
        std::ostringstream output;
        const RawBuffer buffer = bufferOf(0x01, 0xAB);

        const std::ostream& returned = output << buffer;

        EXPECT_EQ(output.str(), "0x01\t0xAB\t\n");
        EXPECT_EQ(&returned, &output) << "operator<< must return the stream to allow chaining";
    }

    /// @brief Verifies that streaming an empty buffer writes only a newline.
    TEST(RawBufferFormat, GivenEmptyBufferWhenStreamedThenOnlyNewlineIsWritten)
    {
        std::ostringstream output;

        output << RawBuffer{};

        EXPECT_EQ(output.str(), "\n");
    }

    /// @brief Verifies that a header is written on its own line, followed by a colon.
    TEST(RawBufferFormat, WhenConvertedToStringWithHeaderThenHeaderLinePrecedesBytes)
    {
        EXPECT_EQ(to_string(bufferOf(0x01, 0xAB), "Packet"), "Packet:\n0x01\t0xAB\t\n");
    }

    /// @brief Verifies that without a header (or with an empty one) only the bytes and a newline are returned.
    TEST(RawBufferFormat, WhenConvertedToStringWithoutHeaderThenOnlyBytesAndNewlineAreReturned)
    {
        const RawBuffer buffer = bufferOf(0x01, 0xAB);

        EXPECT_EQ(to_string(buffer), "0x01\t0xAB\t\n");
        EXPECT_EQ(to_string(buffer, ""), to_string(buffer)) << "an empty header must be treated as no header";
    }

    /// @brief Verifies that converting an empty buffer returns only a newline.
    TEST(RawBufferFormat, GivenEmptyBufferWhenConvertedToStringThenOnlyNewlineIsReturned)
    {
        EXPECT_EQ(to_string(RawBuffer{}), "\n");
    }
} // namespace
