#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <ranges>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <rawbuffer/rawbuffer.hpp>

namespace
{
    using ::testing::ElementsAre;
    using ::testing::IsEmpty;

    /// @brief Creates a buffer holding the given byte values.
    /// @param values The byte values, e.g. `bufferOf(0x01, 0xAB)`.
    /// @return A buffer containing the values in order.
    constexpr RawBuffer bufferOf(std::integral auto... values)
    {
        return RawBuffer(std::array{static_cast<std::byte>(values)...});
    }

    static_assert(std::ranges::contiguous_range<RawBuffer> && std::ranges::contiguous_range<const RawBuffer>);
    static_assert(std::ranges::sized_range<RawBuffer>);
    static_assert(std::is_nothrow_default_constructible_v<RawBuffer>, "an empty buffer must not allocate");
    static_assert(std::is_nothrow_move_constructible_v<RawBuffer>);
    static_assert(std::same_as<decltype(std::declval<RawBuffer&>().begin()), RawBuffer::iterator>);
    static_assert(std::same_as<decltype(std::declval<const RawBuffer&>().begin()), RawBuffer::const_iterator>,
                  "a const buffer must only give read access");
    static_assert(std::same_as<decltype(std::declval<const RawBuffer&>().data()), RawBuffer::const_pointer>,
                  "a const buffer must only give read access");
    static_assert(std::same_as<decltype(std::declval<RawBuffer&>()[0]), RawBuffer::reference>);
    static_assert(std::same_as<decltype(std::declval<const RawBuffer&>()[0]), RawBuffer::const_reference>
                      && std::same_as<decltype(std::declval<const RawBuffer&>().at(0)), RawBuffer::const_reference>
                      && std::same_as<decltype(std::declval<const RawBuffer&>().front()), RawBuffer::const_reference>
                      && std::same_as<decltype(std::declval<const RawBuffer&>().back()), RawBuffer::const_reference>,
                  "element access on a const buffer must only give read access");
    static_assert(std::same_as<decltype(bufferOf(1) <=> bufferOf(2)), std::strong_ordering>);
    static_assert(bufferOf(0x01) + bufferOf(0x02) == bufferOf(0x01, 0x02),
                  "concatenation and comparison must work in constant expressions");

    /// @brief Verifies that a default-constructed buffer holds no bytes.
    TEST(RawBufferAccess, WhenDefaultConstructedThenIsEmpty)
    {
        const RawBuffer buffer;

        EXPECT_TRUE(buffer.empty());
        EXPECT_EQ(buffer.size(), 0U);
        EXPECT_EQ(buffer.begin(), buffer.end());
    }

    /// @brief Verifies that reserving grows the capacity without changing the bytes.
    TEST(RawBufferAccess, WhenReservedThenCapacityGrowsAndBytesAreUnchanged)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02);

        buffer.reserve(256);

        EXPECT_GE(buffer.capacity(), 256U);
        EXPECT_THAT(buffer, ElementsAre(std::byte{0x01}, std::byte{0x02}));
    }

    /// @brief Verifies that clearing removes all bytes but keeps the allocation for reuse.
    TEST(RawBufferAccess, WhenClearedThenIsEmptyAndKeepsCapacity)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02, 0x03);
        const auto capacity = buffer.capacity();

        buffer.clear();

        EXPECT_THAT(buffer, IsEmpty());
        EXPECT_EQ(buffer.capacity(), capacity) << "clear() must keep the allocation so the buffer can be reused";
    }

    /// @brief Verifies writing through data() and iterators, and reading through const data().
    TEST(RawBufferAccess, WhenWrittenThroughDataAndIteratorsThenStoredBytesChange)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02);

        *buffer.data() = std::byte{0xAA};
        buffer.begin()[1] = std::byte{0xBB};

        const RawBuffer& constBuffer = buffer;
        EXPECT_THAT(std::span(constBuffer.data(), constBuffer.size()), ElementsAre(std::byte{0xAA}, std::byte{0xBB}));
    }

    /// @brief Verifies that a buffer can be passed wherever a span of bytes is expected.
    TEST(RawBufferAccess, WhenViewedAsSpanThenAllBytesAreVisibleInOrder)
    {
        const RawBuffer buffer = bufferOf(0x01, 0x02, 0x03);

        const std::span<const std::byte> bytes = buffer;

        EXPECT_THAT(bytes, ElementsAre(std::byte{0x01}, std::byte{0x02}, std::byte{0x03}));
    }

    /// @brief Verifies reading and writing bytes by index without bounds checking.
    TEST(RawBufferElementAccess, WhenIndexedThenByteAtThatPositionIsReadAndWritten)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02, 0x03);

        buffer[1] = std::byte{0xBB};

        const RawBuffer& constBuffer = buffer;
        EXPECT_EQ(constBuffer[0], std::byte{0x01});
        EXPECT_EQ(constBuffer[1], std::byte{0xBB});
        EXPECT_EQ(constBuffer[2], std::byte{0x03});
    }

    /// @brief Verifies bounds-checked access to valid indices.
    TEST(RawBufferElementAccess, WhenAccessedWithAtInsideBoundsThenByteIsReadAndWritten)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02);

        buffer.at(1) = std::byte{0xBB};

        EXPECT_EQ(std::as_const(buffer).at(0), std::byte{0x01});
        EXPECT_EQ(std::as_const(buffer).at(1), std::byte{0xBB});
    }

    /// @brief Verifies that bounds-checked access past the last byte throws instead of reading out of bounds.
    TEST(RawBufferElementAccess, WhenAccessedWithAtOutsideBoundsThenOutOfRangeIsThrown)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02);

        EXPECT_THROW(static_cast<void>(buffer.at(2)), std::out_of_range) << "index == size() is out of bounds";
        EXPECT_THROW(static_cast<void>(RawBuffer{}.at(0)), std::out_of_range) << "an empty buffer has no bytes";
    }

    /// @brief Verifies reading and writing the first and last bytes.
    TEST(RawBufferElementAccess, WhenFrontAndBackAreAccessedThenFirstAndLastBytesAreReadAndWritten)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02, 0x03);

        buffer.front() = std::byte{0xAA};
        buffer.back() = std::byte{0xCC};

        EXPECT_EQ(std::as_const(buffer).front(), std::byte{0xAA});
        EXPECT_EQ(std::as_const(buffer).back(), std::byte{0xCC});
        EXPECT_THAT(buffer, ElementsAre(std::byte{0xAA}, std::byte{0x02}, std::byte{0xCC}));
    }

    /// @brief Verifies removing one byte and the returned iterator.
    TEST(RawBufferRemoval, WhenSingleByteIsErasedThenFollowingBytesMoveUp)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02, 0x03);

        const auto next = buffer.erase(buffer.begin() + 1);

        EXPECT_THAT(buffer, ElementsAre(std::byte{0x01}, std::byte{0x03}));
        EXPECT_EQ(*next, std::byte{0x03}) << "erase must return the byte that followed the removed one";
    }

    /// @brief Verifies removing a range of bytes and the returned iterator.
    TEST(RawBufferRemoval, WhenRangeIsErasedThenRemainingBytesAreJoined)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02, 0x03, 0x04);

        const auto next = buffer.erase(buffer.begin() + 1, buffer.begin() + 3);

        EXPECT_THAT(buffer, ElementsAre(std::byte{0x01}, std::byte{0x04}));
        EXPECT_EQ(*next, std::byte{0x04}) << "erase must return the byte that followed the removed range";
    }

    /// @brief Verifies the stream use case: consuming a parsed frame keeps the partial next frame.
    TEST(RawBufferRemoval, GivenFrameAndPartialFrameWhenFrameIsConsumedThenPartialFrameMovesToFront)
    {
        RawBuffer buffer = bufferOf(0x02, 0xAA, 0xBB, 0x03, 0xCC); // [len 2: AA BB][len 3: CC ...]
        const auto capacity = buffer.capacity();

        buffer.consume(3);

        EXPECT_THAT(buffer, ElementsAre(std::byte{0x03}, std::byte{0xCC}))
            << "the incomplete next frame must remain for the next receive";
        EXPECT_EQ(buffer.capacity(), capacity) << "consume must keep the allocation";
    }

    /// @brief Verifies the edge cases of consuming nothing and consuming everything.
    TEST(RawBufferRemoval, WhenZeroOrAllBytesAreConsumedThenBufferIsUnchangedOrEmpty)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02);

        buffer.consume(0);
        EXPECT_THAT(buffer, ElementsAre(std::byte{0x01}, std::byte{0x02})) << "consuming 0 bytes must change nothing";

        buffer.consume(buffer.size());
        EXPECT_THAT(buffer, IsEmpty());
    }

    /// @brief Verifies that growing appends zero bytes, e.g. before receiving into data() + oldSize.
    TEST(RawBufferResize, WhenGrownThenAddedBytesAreZero)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02);

        buffer.resize(4);

        EXPECT_THAT(buffer, ElementsAre(std::byte{0x01}, std::byte{0x02}, std::byte{0x00}, std::byte{0x00}));
    }

    /// @brief Verifies that shrinking removes trailing bytes, e.g. down to the number actually received.
    TEST(RawBufferResize, WhenShrunkThenTrailingBytesAreRemoved)
    {
        RawBuffer buffer = bufferOf(0x01, 0x02, 0x03);

        buffer.resize(1);

        EXPECT_THAT(buffer, ElementsAre(std::byte{0x01}));
    }

    /// @brief Verifies that copying a non-const buffer creates an equal, independent buffer.
    TEST(RawBufferCopy, WhenNonConstBufferIsCopiedThenCopyIsEqualAndIndependent)
    {
        RawBuffer original = bufferOf(0x01, 0x02);

        const RawBuffer copy(original);
        original += std::byte{0x03};

        EXPECT_THAT(copy, ElementsAre(std::byte{0x01}, std::byte{0x02}))
            << "the copy must not share storage with the original";
    }

    /// @brief Verifies that moving transfers the storage instead of copying the bytes.
    TEST(RawBufferCopy, WhenMovedThenDestinationTakesOverTheStorage)
    {
        RawBuffer source = bufferOf(0x01, 0x02);
        const std::byte* const storage = source.data();

        const RawBuffer destination(std::move(source));

        EXPECT_EQ(destination.data(), storage) << "moving must not copy the bytes";
        EXPECT_THAT(destination, ElementsAre(std::byte{0x01}, std::byte{0x02}));
    }

    /// @brief Verifies that adding two buffers yields lhs followed by rhs and leaves both unchanged.
    TEST(RawBufferConcatenation, WhenTwoBuffersAreAddedThenResultHoldsLhsFollowedByRhs)
    {
        const RawBuffer lhs = bufferOf(0x01, 0x02);
        const RawBuffer rhs = bufferOf(0x03);

        const RawBuffer result = lhs + rhs;

        EXPECT_THAT(result, ElementsAre(std::byte{0x01}, std::byte{0x02}, std::byte{0x03}));
        EXPECT_THAT(lhs, ElementsAre(std::byte{0x01}, std::byte{0x02})) << "operands must not be modified";
        EXPECT_THAT(rhs, ElementsAre(std::byte{0x03})) << "operands must not be modified";
    }

    /// @brief Verifies that an empty operand does not change the result.
    TEST(RawBufferConcatenation, GivenEmptyOperandWhenAddedThenResultEqualsOtherOperand)
    {
        const RawBuffer empty;
        const RawBuffer filled = bufferOf(0x12);

        EXPECT_EQ(empty + filled, filled);
        EXPECT_EQ(filled + empty, filled);
        EXPECT_THAT(empty + empty, IsEmpty());
    }

    /// @brief Verifies that chained additions concatenate all buffers in order.
    TEST(RawBufferConcatenation, WhenChainedThenAllBuffersAreConcatenatedInOrder)
    {
        const RawBuffer first = bufferOf(0x01);
        const RawBuffer second = bufferOf(0x02);
        const RawBuffer third = bufferOf(0x03);

        EXPECT_THAT(first + second + third, ElementsAre(std::byte{0x01}, std::byte{0x02}, std::byte{0x03}));
    }

    /// @brief Verifies that a temporary left operand is appended to instead of being copied.
    TEST(RawBufferConcatenation, WhenLhsIsTemporaryThenItsStorageIsReused)
    {
        RawBuffer lhs = bufferOf(0x01);
        lhs.reserve(2);
        const std::byte* const storage = lhs.data();

        const RawBuffer result = std::move(lhs) + bufferOf(0x02);

        EXPECT_EQ(result.data(), storage) << "a temporary left operand must be reused, not copied";
        EXPECT_THAT(result, ElementsAre(std::byte{0x01}, std::byte{0x02}));
    }

    /// @brief Verifies equality and three-way comparison of buffers with the same bytes.
    TEST(RawBufferComparison, WhenBuffersHoldSameBytesThenTheyAreEqual)
    {
        EXPECT_EQ(bufferOf(0x01, 0x02), bufferOf(0x01, 0x02));
        EXPECT_TRUE(std::is_eq(bufferOf(0x01, 0x02) <=> bufferOf(0x01, 0x02)));
        EXPECT_NE(bufferOf(0x01), bufferOf(0x02));
    }

    /// @brief Verifies that the first differing byte decides the order, comparing bytes as unsigned values.
    TEST(RawBufferComparison, WhenFirstDifferingByteIsSmallerThenBufferIsLess)
    {
        EXPECT_LT(bufferOf(0x7F), bufferOf(0x80)) << "bytes must compare as unsigned values";
        EXPECT_LT(bufferOf(0x01, 0xFF), bufferOf(0x02)) << "the first differing byte must decide, not the length";
    }

    /// @brief Verifies that the first differing byte also decides when the left buffer is greater.
    TEST(RawBufferComparison, WhenFirstDifferingByteIsGreaterThenBufferIsGreater)
    {
        EXPECT_GT(bufferOf(0x80), bufferOf(0x7F)) << "bytes must compare as unsigned values";
        EXPECT_GT(bufferOf(0x02), bufferOf(0x01, 0xFF)) << "the first differing byte must decide, not the length";
        EXPECT_TRUE(std::is_gt(bufferOf(0x02) <=> bufferOf(0x01)));
    }

    /// @brief Verifies that a buffer that is a prefix of another compares less.
    TEST(RawBufferComparison, GivenPrefixWhenComparedThenShorterBufferIsLess)
    {
        EXPECT_LT(bufferOf(0x01), bufferOf(0x01, 0x00));
        EXPECT_LT(RawBuffer{}, bufferOf(0x00));
    }

    /// @brief Verifies that a buffer that has another as its prefix compares greater.
    TEST(RawBufferComparison, GivenPrefixWhenComparedThenLongerBufferIsGreater)
    {
        EXPECT_GT(bufferOf(0x01, 0x00), bufferOf(0x01));
        EXPECT_GT(bufferOf(0x00), RawBuffer{});
    }
} // namespace
