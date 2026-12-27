#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstddef>
#include <format>
#include <iostream>
#include <random>
#include <ranges>
#include <span>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <rawbuffer/rawbuffer.hpp>

namespace
{
    /// @brief Generates random values for test data.
    struct Random
    {
        /// @brief Returns a random test value of the requested type.
        /// @tparam T The value type to generate.
        template <typename T>
        static T get()
        {
            static std::mt19937_64 engine{
                static_cast<std::mt19937_64::result_type>(std::random_device{}())
            };
            const auto randomValue = engine();
            if constexpr (std::is_same_v<T, char>) {
                return std::bit_cast<char>(static_cast<unsigned char>(randomValue));
            } else {
                return static_cast<T>(randomValue);
            }
        }
    };

    /// @brief Checks that core buffer operations work during constant evaluation.
    constexpr bool supports_constant_evaluation()
    {
        constexpr std::array<unsigned char, 2> source{0x01, 0xAB};
        RawBuffer buffer(source);
        buffer.push_back(std::byte{0x02});

        const RawBuffer suffix(std::byte{0xCD});
        const RawBuffer combined = buffer + suffix;
        const RawBuffer& constCombined = combined;

        return combined.size() == 4
            && *combined.begin() == std::byte{0x01}
            && *(combined.begin() + 1) == std::byte{0xAB}
            && *(combined.begin() + 2) == std::byte{0x02}
            && *(constCombined.begin() + 3) == std::byte{0xCD}
            && combined.end() - combined.begin() == 4;
    }

    static_assert(supports_constant_evaluation());
    static_assert(std::ranges::contiguous_range<RawBuffer>);
    static_assert(std::ranges::contiguous_range<const RawBuffer>);
} // namespace

namespace
{
    /// @brief Provides a cleared RawBuffer for each test.
    class RawBufferFixture : public ::testing::Test
    {
    protected:
        /// @brief Clears the buffer before each test.
        void SetUp() override
        {
            rawBuffer.clear();
        }

    public:
        /// @brief Buffer shared by the fixture's tests.
        RawBuffer rawBuffer;
    };

    /// @brief Verifies that a default-constructed buffer is empty.
    TEST_F(RawBufferFixture, StartsEmpty)
    {
        EXPECT_EQ(rawBuffer.size(), 0);
        EXPECT_TRUE(rawBuffer.empty());
    }

    /// @brief Verifies reserving capacity and accessing the stored bytes through data().
    TEST_F(RawBufferFixture, ReservesAndExposesData)
    {
        rawBuffer.reserve(256);
        EXPECT_GE(rawBuffer.capacity(), 256);

        rawBuffer.push_back(std::byte{0xAB});
        EXPECT_EQ(rawBuffer.data()[0], std::byte{0xAB});
        rawBuffer.data()[0] = std::byte{0xCD};
        EXPECT_EQ(rawBuffer.data()[0], std::byte{0xCD});

        const RawBuffer& constBuffer = rawBuffer;
        EXPECT_EQ(constBuffer.data()[0], std::byte{0xCD});
    }

    /// @brief Verifies construction from a std::byte value.
    TEST_F(RawBufferFixture, ConstructsFromSingleByte)
    {
        const auto testByte = Random::get<std::byte>();
        const RawBuffer buffer(testByte);

        EXPECT_EQ(buffer.size(), 1);
        EXPECT_THAT(buffer, ::testing::ElementsAre(testByte));
    }

    /// @brief Verifies construction from a char value.
    TEST_F(RawBufferFixture, ConstructsFromSingleChar)
    {
        const auto testChar = Random::get<char>();
        const RawBuffer buffer(testChar);

        EXPECT_EQ(buffer.size(), 1);
        EXPECT_THAT(buffer, ::testing::ElementsAre(static_cast<RawBuffer::value_type>(testChar)));
    }

    /// @brief Verifies construction from a vector of bytes.
    TEST_F(RawBufferFixture, ConstructsFromByteContainer)
    {
        std::vector<std::byte> testData(256);
        std::ranges::generate(testData, [] { return Random::get<std::byte>(); });

        const RawBuffer buffer(testData);

        EXPECT_EQ(buffer.size(), testData.size());
        EXPECT_THAT(buffer, ::testing::ElementsAreArray(testData));
    }

    /// @brief Verifies construction from a vector of chars.
    TEST_F(RawBufferFixture, ConstructsFromCharContainer)
    {
        std::vector<char> testData(350);
        std::ranges::generate(testData, [] { return Random::get<char>(); });

        const RawBuffer buffer(testData);

        EXPECT_EQ(buffer.size(), testData.size());
        EXPECT_THAT(buffer, ::testing::Pointwise(::testing::Truly([](const auto& elements) {
            return std::get<0>(elements) == static_cast<RawBuffer::value_type>(std::get<1>(elements));
        }), testData));
    }

    /// @brief Verifies construction from a C-style byte array.
    TEST_F(RawBufferFixture, ConstructsFromRawByteArray)
    {
        constexpr size_t arraySize = 800;
        std::byte rawArrayOfByte[arraySize];
        std::ranges::generate(rawArrayOfByte, [] { return Random::get<std::byte>(); });

        const RawBuffer buffer(rawArrayOfByte);

        EXPECT_EQ(buffer.size(), arraySize);
        EXPECT_THAT(buffer, ::testing::ElementsAreArray(rawArrayOfByte));
    }

    /// @brief Verifies construction from a C-style char array.
    TEST_F(RawBufferFixture, ConstructsFromRawCharArray)
    {
        constexpr size_t arraySize = 800;
        char rawArrayOfChar[arraySize];
        std::ranges::generate(rawArrayOfChar, [] { return Random::get<char>(); });

        const RawBuffer buffer(rawArrayOfChar);

        EXPECT_EQ(buffer.size(), arraySize);
        EXPECT_THAT(buffer, ::testing::Pointwise(::testing::Truly([](const auto& elements) {
            return std::get<0>(elements) == static_cast<RawBuffer::value_type>(std::get<1>(elements));
        }), rawArrayOfChar));
    }

    /// @brief Verifies that clearing removes all stored bytes.
    TEST_F(RawBufferFixture, ClearsBuffer)
    {
        rawBuffer += static_cast<std::byte>(0x01);
        rawBuffer += static_cast<std::byte>(0x02);
        rawBuffer += static_cast<std::byte>(0x03);
        rawBuffer.clear();

        EXPECT_EQ(rawBuffer.size(), 0);
    }

    /// @brief Verifies appending one char value.
    TEST_F(RawBufferFixture, AppendsSingleChar)
    {
        const char testChar = Random::get<char>();
        rawBuffer += testChar;

        EXPECT_EQ(rawBuffer.size(), 1);
        EXPECT_THAT(rawBuffer, ::testing::ElementsAre(static_cast<RawBuffer::value_type>(testChar)));
    }

    /// @brief Verifies appending one unsigned char value.
    TEST_F(RawBufferFixture, AppendsSingleUnsignedChar)
    {
        const auto testUnsignedChar = Random::get<unsigned char>();
        rawBuffer += testUnsignedChar;

        EXPECT_EQ(rawBuffer.size(), 1);
        EXPECT_THAT(rawBuffer, ::testing::ElementsAre(static_cast<RawBuffer::value_type>(testUnsignedChar)));
    }

    /// @brief Verifies appending a vector of chars.
    TEST_F(RawBufferFixture, AppendsVectorOfChars)
    {
        std::vector<char> vectorOfChar(487);
        std::ranges::generate(vectorOfChar, [] { return Random::get<char>(); });

        rawBuffer += vectorOfChar;

        EXPECT_EQ(rawBuffer.size(), vectorOfChar.size());
        EXPECT_THAT(rawBuffer, ::testing::Pointwise(::testing::Truly([](const auto& elements) {
            return std::get<0>(elements) == static_cast<RawBuffer::value_type>(std::get<1>(elements));
        }), vectorOfChar));
    }

    /// @brief Verifies constructing from and appending an empty byte range.
    TEST_F(RawBufferFixture, HandlesEmptyRange)
    {
        const std::array<unsigned char, 0> emptyRange{};
        const RawBuffer constructedBuffer(emptyRange);

        EXPECT_TRUE(constructedBuffer.empty());

        rawBuffer += std::byte{0xAB};
        rawBuffer += emptyRange;

        EXPECT_THAT(rawBuffer, ::testing::ElementsAre(std::byte{0xAB}));
    }

    /// @brief Verifies appending from a non-const input-only range.
    TEST_F(RawBufferFixture, AppendsInputOnlyRange)
    {
        std::istringstream input("abc");
        auto characters = std::ranges::istream_view<char>(input);

        rawBuffer += characters;

        EXPECT_THAT(rawBuffer, ::testing::ElementsAre(
            static_cast<std::byte>('a'),
            static_cast<std::byte>('b'),
            static_cast<std::byte>('c')));
    }

    /// @brief Verifies appending a std::array of chars.
    TEST_F(RawBufferFixture, AppendsArrayOfChars)
    {
        constexpr size_t arraySize = 600;
        std::array<char, arraySize> arrayOfChar{};
        std::ranges::generate(arrayOfChar, [] { return Random::get<char>(); });

        rawBuffer += arrayOfChar;

        EXPECT_EQ(rawBuffer.size(), arrayOfChar.size());
        EXPECT_THAT(rawBuffer, ::testing::Pointwise(::testing::Truly([](const auto& elements) {
            return std::get<0>(elements) == static_cast<RawBuffer::value_type>(std::get<1>(elements));
        }), arrayOfChar));
    }

    /// @brief Verifies appending a C-style char array.
    TEST_F(RawBufferFixture, AppendsRawCharArray)
    {
        constexpr size_t arraySize = 700;
        char rawArrayOfChar[arraySize]{};
        std::ranges::generate(rawArrayOfChar, [] { return Random::get<char>(); });

        rawBuffer += rawArrayOfChar;

        EXPECT_EQ(rawBuffer.size(), arraySize);
        EXPECT_THAT(rawBuffer, ::testing::Pointwise(::testing::Truly([](const auto& elements) {
            return std::get<0>(elements) == static_cast<RawBuffer::value_type>(std::get<1>(elements));
        }), rawArrayOfChar));
    }

    /// @brief Verifies appending a span of bytes.
    TEST_F(RawBufferFixture, AppendsByteSpan)
    {
        constexpr size_t spanSize = 200;
        std::array<std::byte, spanSize> array{};
        std::ranges::generate(array, [] { return Random::get<std::byte>(); });
        const std::span<std::byte> span{array};

        rawBuffer += span;

        EXPECT_EQ(rawBuffer.size(), spanSize);
        EXPECT_THAT(rawBuffer, ::testing::ElementsAreArray(array));
    }

    /// @brief Verifies appending a std::array of bytes.
    TEST_F(RawBufferFixture, AppendsByteArray)
    {
        constexpr size_t arraySize = 600;
        std::array<std::byte, arraySize> arrayOfByte{};
        std::ranges::generate(arrayOfByte, [] { return Random::get<std::byte>(); });

        rawBuffer += arrayOfByte;

        EXPECT_EQ(rawBuffer.size(), arrayOfByte.size());
        EXPECT_THAT(rawBuffer, ::testing::ElementsAreArray(arrayOfByte));
    }

    /// @brief Verifies appending a C-style byte array.
    TEST_F(RawBufferFixture, AppendsRawByteArray)
    {
        constexpr size_t arraySize = 800;
        std::byte rawArrayOfByte[arraySize];
        std::ranges::generate(rawArrayOfByte, [] { return Random::get<std::byte>(); });

        rawBuffer += rawArrayOfByte;

        EXPECT_EQ(rawBuffer.size(), arraySize);
        EXPECT_THAT(rawBuffer, ::testing::ElementsAreArray(rawArrayOfByte));
    }

    /// @brief Verifies appending the contents of another RawBuffer.
    TEST_F(RawBufferFixture, AppendsAnotherBuffer)
    {
        const auto initialSize = static_cast<size_t>(Random::get<unsigned short>());
        for (size_t i = 0; i < initialSize; i++)
        {
            rawBuffer += Random::get<unsigned char>();
        }
        std::vector<std::byte> initialBuffer{rawBuffer.begin(), rawBuffer.end()};

        RawBuffer otherRawBuffer;
        const auto sizeOfOtherRawBuffer = static_cast<size_t>(Random::get<unsigned short>());
        for (size_t i = 0; i < sizeOfOtherRawBuffer; i++)
        {
            otherRawBuffer += Random::get<unsigned char>();
        }

        rawBuffer += otherRawBuffer;

        EXPECT_EQ(rawBuffer.size(), initialSize + sizeOfOtherRawBuffer);
        std::vector<std::byte> expectedBuffer;
        expectedBuffer.reserve(initialSize + sizeOfOtherRawBuffer);
        expectedBuffer.insert(expectedBuffer.end(), initialBuffer.begin(), initialBuffer.end());
        expectedBuffer.insert(expectedBuffer.end(), otherRawBuffer.begin(), otherRawBuffer.end());
        EXPECT_THAT(rawBuffer, ::testing::ElementsAreArray(expectedBuffer));
    }

    /// @brief Verifies that appending a buffer to itself duplicates its bytes safely.
    TEST_F(RawBufferFixture, AppendsItself)
    {
        rawBuffer += std::byte{0x12};
        rawBuffer += std::byte{0x34};

        rawBuffer += rawBuffer;

        EXPECT_THAT(rawBuffer, ::testing::ElementsAre(
            std::byte{0x12}, std::byte{0x34}, std::byte{0x12}, std::byte{0x34}));
    }

    /// @brief Verifies concatenation with operator+.
    TEST_F(RawBufferFixture, ConcatenatesWithAdditionOperator)
    {
        RawBuffer buffer1;
        RawBuffer buffer2;
        constexpr size_t size1 = 1000;
        constexpr size_t size2 = 2000;
        for (size_t i = 0; i < size1; i++)
        {
            buffer1 += Random::get<unsigned char>();
        }
        for (size_t i = 0; i < size2; i++)
        {
            buffer2 += Random::get<unsigned char>();
        }

        const RawBuffer concatenatedBuffer = buffer1 + buffer2;

        EXPECT_EQ(concatenatedBuffer.size(), size1 + size2);
        std::vector<std::byte> expectedBuffer;
        expectedBuffer.reserve(size1 + size2);
        expectedBuffer.insert(expectedBuffer.end(), buffer1.begin(), buffer1.end());
        expectedBuffer.insert(expectedBuffer.end(), buffer2.begin(), buffer2.end());
        EXPECT_THAT(concatenatedBuffer, ::testing::ElementsAreArray(expectedBuffer));
    }

    /// @brief Verifies concatenation when either or both buffers are empty.
    TEST_F(RawBufferFixture, ConcatenatesWithEmptyBuffers)
    {
        const RawBuffer emptyBuffer;
        RawBuffer populatedBuffer;
        populatedBuffer += std::byte{0x12};

        EXPECT_EQ(emptyBuffer + populatedBuffer, populatedBuffer);
        EXPECT_EQ(populatedBuffer + emptyBuffer, populatedBuffer);
        EXPECT_EQ(emptyBuffer + emptyBuffer, emptyBuffer);
    }

    /// @brief Verifies range-based iteration over stored bytes.
    TEST_F(RawBufferFixture, IteratesWithRangeBasedForLoop)
    {
        constexpr size_t bufferSize = 120;
        for (size_t elem = 0; elem < bufferSize; elem++)
        {
            rawBuffer += static_cast<std::byte>(elem);
        }

        size_t count = 0;
        for (const auto& byte : rawBuffer)
        {
            EXPECT_EQ(byte, static_cast<std::byte>(count++));
        }
        EXPECT_EQ(count, bufferSize);
    }

    /// @brief Verifies equality comparison for buffers with matching bytes.
    TEST_F(RawBufferFixture, ComparesEqualBuffers)
    {
        RawBuffer buffer1;
        RawBuffer buffer2;
        constexpr size_t size = 100;
        for (size_t i = 0; i < size; i++)
        {
            const auto element = Random::get<std::byte>();
            buffer1 += element;
            buffer2 += element;
        }

        EXPECT_EQ(buffer1, buffer2);
    }

    /// @brief Verifies the hexadecimal representation written to a stream.
    TEST_F(RawBufferFixture, StreamsBuffer)
    {
        constexpr size_t size = 30;
        for (size_t i = 0; i < size; i++)
        {
            rawBuffer += Random::get<std::byte>();
        }

        std::string expectedOutput;
        for (const auto& data : rawBuffer) {
            char temp[20] = {};
            const int written = std::snprintf(
                temp, sizeof(temp), "0x%02X\t", static_cast<unsigned int>(data));
            ASSERT_GE(written, 0);
            ASSERT_LT(static_cast<std::size_t>(written), sizeof(temp));
            expectedOutput.append(temp, static_cast<std::size_t>(written));
        }
        expectedOutput += '\n';

        testing::internal::CaptureStdout();
        std::cout << rawBuffer;
        const std::string actualOutput = testing::internal::GetCapturedStdout();
        EXPECT_EQ(actualOutput, expectedOutput);
    }

    /// @brief Verifies string conversion with a header.
    TEST_F(RawBufferFixture, ConvertsBufferToString)
    {
        constexpr size_t size = 30;
        for (size_t i = 0; i < size; i++)
        {
            rawBuffer += Random::get<std::byte>();
        }

        const std::string header = "Header";
        std::string expectedOutput = header + ":\n";
        for (const auto& data : rawBuffer) {
            char temp[20] = {};
            const int written = std::snprintf(
                temp, sizeof(temp), "0x%02X\t", static_cast<unsigned int>(data));
            ASSERT_GE(written, 0);
            ASSERT_LT(static_cast<std::size_t>(written), sizeof(temp));
            expectedOutput.append(temp, static_cast<std::size_t>(written));
        }
        expectedOutput += '\n';

        const std::string actualOutput = to_string(rawBuffer, header);
        EXPECT_EQ(actualOutput, expectedOutput);
    }

    /// @brief Verifies string conversion of an empty buffer without a header.
    TEST_F(RawBufferFixture, ConvertsEmptyBufferToStringWithoutHeader)
    {
        EXPECT_EQ(to_string(rawBuffer), "\n");
    }

    /// @brief Verifies formatting a buffer with std::format.
    TEST_F(RawBufferFixture, FormatsBufferWithStdFormat)
    {
        rawBuffer += static_cast<std::byte>(0x01);
        rawBuffer += static_cast<std::byte>(0xAB);

        EXPECT_EQ(std::format("{}", rawBuffer), "0x01\t0xAB\t\n");
    }

    /// @brief Verifies that formatting rejects a non-empty runtime format specifier.
    TEST_F(RawBufferFixture, RejectsUnsupportedFormatSpecifier)
    {
        EXPECT_THROW(
            static_cast<void>(std::vformat("{:x}", std::make_format_args(rawBuffer))),
            std::format_error);
    }
} // namespace
