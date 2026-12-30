#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <rawbuffer/rawbuffer.hpp>

namespace
{
    using ::testing::ElementsAre;
    using ::testing::ElementsAreArray;
    using ::testing::IsEmpty;

    /// @brief Test bytes covering zero, the signed/unsigned boundary, and the maximum value.
    constexpr std::array testBytes{std::byte{0x00}, std::byte{0x7F}, std::byte{0x80}, std::byte{0xFF}};

    /// @brief Returns testBytes as elements of type T with the same bit patterns.
    /// @tparam T A one-byte element type.
    template <OneByteData T>
    constexpr std::array<T, testBytes.size()> testBytesAs()
    {
        return std::bit_cast<std::array<T, testBytes.size()>>(testBytes);
    }

    /// @brief Returns a buffer whose size equals its capacity, so any further append must reallocate.
    RawBuffer makeFullBuffer()
    {
        RawBuffer buffer;
        buffer.reserve(64);
        while (buffer.size() < buffer.capacity()) {
            buffer.push_back(static_cast<std::byte>(buffer.size()));
        }
        return buffer;
    }

    static_assert(OneByteData<std::byte> && OneByteData<char> && OneByteData<char8_t>);
    static_assert(!OneByteData<int> && !OneByteData<char16_t>, "only one-byte types may be stored");
    static_assert(OneByteRange<std::string_view> && OneByteRange<std::span<const std::byte>>);
    static_assert(!OneByteRange<std::vector<int>>, "ranges of wider elements must be rejected");
    static_assert(!std::constructible_from<RawBuffer, int>, "multi-byte values must be rejected");
    static_assert(!std::is_convertible_v<std::vector<std::byte>, RawBuffer>, "range construction must be explicit");
    static_assert([] {
        RawBuffer buffer(testBytes);
        buffer.push_back(std::byte{0x01});
        buffer += buffer;
        return buffer.size() == 2 * (testBytes.size() + 1);
    }(), "construction and appending must work in constant expressions");

    /// @brief Satisfied if append_value accepts a value of type T.
    template <typename T>
    concept AppendableValue = requires(RawBuffer& buffer, T value) {
        buffer.append_value(value, std::endian::big);
    };

    static_assert(AppendableValue<std::uint32_t> && AppendableValue<std::int8_t>);
    static_assert(!AppendableValue<bool> && !AppendableValue<double>, "only numeric integers may be appended as values");
    static_assert([] {
        RawBuffer buffer;
        buffer.append_value(std::uint16_t{0x0102}, std::endian::big);
        return buffer.size() == 2 && buffer[0] == std::byte{0x01} && buffer[1] == std::byte{0x02};
    }(), "append_value must work in constant expressions");

    /// @brief Typed fixture that runs the same input tests for every supported element type.
    /// @tparam T The one-byte element type under test.
    template <typename T>
    class RawBufferElementTypeTest : public ::testing::Test
    {
    };

    /// @brief Names typed tests after their element type, e.g. `RawBufferElementTypeTest/Char`.
    struct ElementTypeName
    {
        /// @brief Returns the readable name of element type T.
        template <typename T>
        static std::string GetName(int /*index*/)
        {
            if constexpr (std::same_as<T, std::byte>) { return "Byte"; }
            else if constexpr (std::same_as<T, char>) { return "Char"; }
            else if constexpr (std::same_as<T, signed char>) { return "SignedChar"; }
            else if constexpr (std::same_as<T, unsigned char>) { return "UnsignedChar"; }
            else { return "Char8"; }
        }
    };

    /// @brief All one-byte element types RawBuffer accepts.
    using OneByteTypes = ::testing::Types<std::byte, char, signed char, unsigned char, char8_t>;
    TYPED_TEST_SUITE(RawBufferElementTypeTest, OneByteTypes, ElementTypeName);

    /// @brief Verifies that a buffer constructed from one value stores exactly that byte.
    TYPED_TEST(RawBufferElementTypeTest, WhenConstructedFromSingleValueThenStoresThatByte)
    {
        const RawBuffer buffer(testBytesAs<TypeParam>().back());

        EXPECT_THAT(buffer, ElementsAre(testBytes.back()));
    }

    /// @brief Verifies that push_back and operator+= append single values in order.
    TYPED_TEST(RawBufferElementTypeTest, WhenSingleValuesAreAppendedThenBytesAreStoredInOrder)
    {
        RawBuffer pushed;
        RawBuffer added;

        for (const auto value : testBytesAs<TypeParam>()) {
            pushed.push_back(value);
            added += value;
        }

        EXPECT_THAT(pushed, ElementsAreArray(testBytes));
        EXPECT_EQ(added, pushed) << "operator+= must behave like push_back";
    }

    /// @brief Verifies constructing from a std::array, a C-style array, and a std::vector,
    /// and with the std::from_range constructor.
    TYPED_TEST(RawBufferElementTypeTest, WhenConstructedFromRangeThenStoresAllBytes)
    {
        const auto array = testBytesAs<TypeParam>();
        TypeParam cArray[testBytes.size()]{};
        std::ranges::copy(array, cArray);
        const std::vector<TypeParam> vector(std::from_range, array);

        EXPECT_THAT(RawBuffer(array), ElementsAreArray(testBytes)) << "from std::array";
        EXPECT_THAT(RawBuffer(cArray), ElementsAreArray(testBytes)) << "from C-style array";
        EXPECT_THAT(RawBuffer(vector), ElementsAreArray(testBytes)) << "from std::vector";
        EXPECT_THAT(RawBuffer(std::from_range, vector), ElementsAreArray(testBytes)) << "with std::from_range";
    }

    /// @brief Verifies appending a std::array, a C-style array, a std::vector, and a std::span.
    TYPED_TEST(RawBufferElementTypeTest, WhenRangesOfEachKindAreAppendedThenBytesAreAppendedInOrder)
    {
        const auto array = testBytesAs<TypeParam>();
        TypeParam cArray[testBytes.size()]{};
        std::ranges::copy(array, cArray);
        const std::vector<TypeParam> vector(std::from_range, array);

        RawBuffer buffer;
        buffer += array;
        buffer += cArray;
        buffer += vector;
        buffer.append_range(std::span(vector));

        const auto expected = std::views::repeat(testBytes, 4) | std::views::join | std::ranges::to<std::vector>();
        EXPECT_THAT(buffer, ElementsAreArray(expected));
    }

    /// @brief Verifies appending another, separate buffer.
    TEST(RawBufferInput, WhenAnotherBufferIsAppendedThenItsBytesFollowTheExistingBytes)
    {
        RawBuffer buffer(std::byte{0x01});
        const RawBuffer other(testBytes);

        buffer += other;

        EXPECT_THAT(buffer, ElementsAre(std::byte{0x01}, testBytes[0], testBytes[1], testBytes[2], testBytes[3]));
        EXPECT_THAT(other, ElementsAreArray(testBytes)) << "the appended buffer must not be modified";
    }

    /// @brief Verifies that an empty range adds no bytes, whether constructed from or appended.
    TEST(RawBufferInput, GivenEmptyRangeWhenConstructedOrAppendedThenNoBytesAreAdded)
    {
        constexpr std::array<unsigned char, 0> emptyRange{};
        RawBuffer buffer(std::byte{0xAB});

        buffer += emptyRange;

        EXPECT_THAT(RawBuffer(emptyRange), IsEmpty());
        EXPECT_THAT(buffer, ElementsAre(std::byte{0xAB}));
    }

    /// @brief Verifies appending a single-pass input range whose size is not known in advance.
    TEST(RawBufferInput, WhenSinglePassRangeIsAppendedThenAllBytesAreAppended)
    {
        std::istringstream input("abc");
        RawBuffer buffer;

        buffer += std::views::istream<char>(input);

        EXPECT_THAT(buffer, ElementsAre(std::byte{'a'}, std::byte{'b'}, std::byte{'c'}));
    }

    /// @brief Verifies appending views: an unsized byte view and a view producing chars.
    TEST(RawBufferInput, WhenFilteredAndTransformedViewsAreAppendedThenTheirElementsAreAppended)
    {
        RawBuffer buffer;

        buffer += testBytes | std::views::filter([](std::byte value) { return value != std::byte{0x00}; });
        buffer += testBytes | std::views::transform([](std::byte value) { return std::to_integer<char>(value); });

        std::vector<std::byte> expected(std::from_range, testBytes | std::views::drop(1));
        expected.append_range(testBytes);
        EXPECT_THAT(buffer, ElementsAreArray(expected));
    }

    /// @brief Verifies converting a byte range with std::ranges::to.
    TEST(RawBufferInput, WhenByteRangeIsConvertedWithRangesToThenBufferHoldsSameBytes)
    {
        EXPECT_THAT(std::ranges::to<RawBuffer>(testBytes), ElementsAreArray(testBytes));
    }

    /// @brief Documents that a string literal is a char array that includes its terminating NUL,
    /// while std::string_view excludes it.
    TEST(RawBufferInput, GivenStringLiteralWhenUsedAsRangeThenTerminatingNulIsIncluded)
    {
        EXPECT_THAT(RawBuffer("ab"), ElementsAre(std::byte{'a'}, std::byte{'b'}, std::byte{0x00}))
            << "a string literal is a char array, so its terminating NUL is part of the range";
        EXPECT_THAT(RawBuffer(std::string_view{"ab"}), ElementsAre(std::byte{'a'}, std::byte{'b'}))
            << "std::string_view must be used to append text without the terminating NUL";
    }

    /// @brief Verifies big-endian (network byte order) output: most significant byte first.
    TEST(RawBufferInput, WhenValueIsAppendedInBigEndianThenMostSignificantByteComesFirst)
    {
        RawBuffer buffer;

        buffer.append_value(std::uint32_t{0x01020304}, std::endian::big);

        EXPECT_THAT(buffer, ElementsAre(std::byte{0x01}, std::byte{0x02}, std::byte{0x03}, std::byte{0x04}));
    }

    /// @brief Verifies little-endian output: least significant byte first.
    TEST(RawBufferInput, WhenValueIsAppendedInLittleEndianThenLeastSignificantByteComesFirst)
    {
        RawBuffer buffer;

        buffer.append_value(std::uint32_t{0x01020304}, std::endian::little);

        EXPECT_THAT(buffer, ElementsAre(std::byte{0x04}, std::byte{0x03}, std::byte{0x02}, std::byte{0x01}));
    }

    /// @brief Verifies that signed values are written in two's complement and appended after existing bytes.
    TEST(RawBufferInput, WhenSignedValueIsAppendedThenTwosComplementBytesFollowExistingBytes)
    {
        RawBuffer buffer(std::byte{0xAA});

        buffer.append_value(std::int16_t{-2}, std::endian::big);

        EXPECT_THAT(buffer, ElementsAre(std::byte{0xAA}, std::byte{0xFF}, std::byte{0xFE}));
    }

    /// @brief Verifies appending a buffer to itself when the append must reallocate.
    TEST(RawBufferInput, GivenFullBufferWhenAppendedToItselfThenItsBytesAreDuplicated)
    {
        RawBuffer buffer = makeFullBuffer();
        const auto original = std::ranges::to<std::vector>(buffer);

        buffer += buffer;

        const auto expected = std::views::repeat(original, 2) | std::views::join | std::ranges::to<std::vector>();
        EXPECT_THAT(buffer, ElementsAreArray(expected))
            << "self-append must read the original bytes although the storage is reallocated";
    }

    /// @brief Verifies appending a span over the buffer's own bytes when the append must reallocate.
    TEST(RawBufferInput, GivenFullBufferWhenSpanOverOwnBytesIsAppendedThenThoseBytesAreCopied)
    {
        RawBuffer buffer = makeFullBuffer();
        const auto original = std::ranges::to<std::vector>(buffer);

        buffer += std::span(buffer).subspan(1);

        auto expected = original;
        expected.append_range(original | std::views::drop(1));
        EXPECT_THAT(buffer, ElementsAreArray(expected))
            << "a span into the buffer must stay readable while the buffer grows";
    }

    /// @brief Verifies appending a contiguous view (take) of the buffer itself.
    TEST(RawBufferInput, GivenFullBufferWhenTakeViewOfItselfIsAppendedThenViewedBytesAreAppended)
    {
        RawBuffer buffer = makeFullBuffer();
        const auto original = std::ranges::to<std::vector>(buffer);

        buffer += buffer | std::views::take(3);

        auto expected = original;
        expected.append_range(original | std::views::take(3));
        EXPECT_THAT(buffer, ElementsAreArray(expected));
    }

    /// @brief Verifies appending a non-contiguous view (reverse) of the buffer itself.
    TEST(RawBufferInput, GivenFullBufferWhenReversedViewOfItselfIsAppendedThenBytesAreAppendedInReverse)
    {
        RawBuffer buffer = makeFullBuffer();
        const auto original = std::ranges::to<std::vector>(buffer);

        buffer += buffer | std::views::reverse;

        auto expected = original;
        expected.append_range(original | std::views::reverse);
        EXPECT_THAT(buffer, ElementsAreArray(expected));
    }
} // namespace
