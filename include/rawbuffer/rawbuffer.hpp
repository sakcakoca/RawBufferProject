#ifndef RAWBUFFERPROJECT_INCLUDE_RAW_BUFFER_RAW_BUFFER_HPP
#define RAWBUFFERPROJECT_INCLUDE_RAW_BUFFER_RAW_BUFFER_HPP

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <format>
#include <iterator>
#include <limits>
#include <ostream>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(std::numeric_limits<unsigned char>::digits == 8,
              "RawBuffer requires 8-bit bytes (octets), as used by network, serial, and CAN data");

/// @brief Requires a type to occupy exactly one byte.
template <typename T>
concept OneByteData = sizeof(T) == 1
    && requires(T value) {
        static_cast<std::byte>(value);
    };

/// @brief Requires an input range whose elements each occupy one byte.
template <typename T>
concept OneByteRange = std::ranges::input_range<T>
    && OneByteData<std::ranges::range_value_t<T>>
    && requires(const std::ranges::range_reference_t<T>& value) {
        static_cast<std::byte>(value);
    };

/// @brief Stores, appends, accesses, removes, compares, and formats raw byte data.
class RawBuffer
{
private:
    using Storage = std::vector<std::byte>;
    Storage buffer; ///< Stored bytes.

public:
    /// @brief Element type exposed by RawBuffer iterators.
    using value_type = std::byte;
    /// @brief Type used for sizes and capacities.
    using size_type = Storage::size_type;
    /// @brief Type used for iterator differences.
    using difference_type = Storage::difference_type;
    /// @brief Mutable reference type.
    using reference = Storage::reference;
    /// @brief Read-only reference type.
    using const_reference = Storage::const_reference;
    /// @brief Mutable pointer type.
    using pointer = Storage::pointer;
    /// @brief Read-only pointer type.
    using const_pointer = Storage::const_pointer;
    /// @brief Mutable iterator type.
    using iterator = Storage::iterator;
    /// @brief Read-only iterator type.
    using const_iterator = Storage::const_iterator;

    /// @brief Constructs an empty buffer without allocating.
    constexpr RawBuffer() noexcept = default;

    /// @brief Constructs a buffer containing one byte.
    /// @param data The one-byte value to store.
    constexpr explicit RawBuffer(OneByteData auto data)
    {
        push_back(data);
    }

    /// @brief Constructs a buffer from a range of one-byte values.
    /// RawBuffer arguments are excluded so that copies always use the copy constructor.
    /// @tparam T The input range type.
    /// @param range The range whose elements are copied into the buffer.
    template <typename T>
    constexpr explicit RawBuffer(T&& range)
        requires OneByteRange<T> && (!std::same_as<std::remove_cvref_t<T>, RawBuffer>)
    {
        append_range(std::forward<T>(range));
    }

    /// @brief Constructs a buffer from a range of one-byte values, like the
    /// standard containers' `std::from_range` constructors.
    /// @tparam T The input range type.
    /// @param range The range whose elements are copied into the buffer.
    template <OneByteRange T>
    constexpr RawBuffer(std::from_range_t /*tag*/, T&& range)
    {
        append_range(std::forward<T>(range));
    }

    /// @brief Appends one byte to the buffer.
    /// @param data The one-byte value to append.
    constexpr void push_back(OneByteData auto data)
    {
        buffer.push_back(static_cast<value_type>(data));
    }

    /// @brief Appends a range of one-byte data to the buffer.
    /// @tparam T The input range type.
    /// @param range The range whose elements are converted to std::byte and appended.
    ///        It may refer to this buffer's own bytes (e.g. the buffer itself or a view
    ///        over it): unlike insert_range, std::vector::append_range has no
    ///        no-overlap precondition.
    template <typename T>
    constexpr void append_range(T&& range) requires OneByteRange<T>
    {
        if constexpr (std::convertible_to<std::ranges::range_reference_t<T>, value_type>) {
            // Already bytes: lets the vector use its bulk copy.
            buffer.append_range(std::forward<T>(range));
        } else {
            buffer.append_range(std::forward<T>(range)
                | std::views::transform([](const auto& value) {
                    return static_cast<value_type>(value);
                }));
        }
    }

    /// @brief Appends an integer's bytes in the given byte order.
    /// Typical use is building protocol messages, e.g. a big-endian length field:
    /// `buffer.append_value(static_cast<std::uint16_t>(length), std::endian::big);`
    /// @tparam T The integer type; `bool` is excluded because it is not a numeric value.
    /// @param value The integer to append; all `sizeof(T)` bytes are appended.
    /// @param order The byte order to write, e.g. `std::endian::big` for network byte order.
    template <std::integral T>
        requires (!std::same_as<T, bool>)
    constexpr void append_value(T value, std::endian order)
    {
        if (order != std::endian::native) {
            value = std::byteswap(value);
        }
        buffer.append_range(std::bit_cast<std::array<value_type, sizeof(T)>>(value));
    }

    /// @brief Removes the byte at the given position.
    /// @param position Iterator to the byte to remove; must be dereferenceable.
    /// @return Iterator to the byte that followed the removed one.
    constexpr iterator erase(const_iterator position)
    {
        return buffer.erase(position);
    }

    /// @brief Removes the bytes in the range [first, last).
    /// @param first Iterator to the first byte to remove.
    /// @param last Iterator past the last byte to remove.
    /// @return Iterator to the byte that followed the removed range.
    constexpr iterator erase(const_iterator first, const_iterator last)
    {
        return buffer.erase(first, last);
    }

    /// @brief Removes the first `count` bytes, e.g. a fully parsed frame from a stream.
    /// The remaining bytes move to the front and the capacity is kept.
    /// @param count Number of bytes to remove; must not exceed size().
    constexpr void consume(size_type count)
    {
        buffer.erase(buffer.begin(), buffer.begin() + static_cast<difference_type>(count));
    }

    /// @brief Changes the number of stored bytes.
    /// Added bytes are zero; e.g. grow before receiving into `data() + oldSize`,
    /// then shrink to the number of bytes actually received.
    /// @param count The new number of bytes.
    constexpr void resize(size_type count)
    {
        buffer.resize(count);
    }

    /// @brief Removes all bytes while retaining the buffer's capacity.
    constexpr void clear() noexcept
    {
        buffer.clear();
    }

    /// @brief Returns whether the buffer contains no bytes.
    [[nodiscard]] constexpr bool empty() const noexcept
    {
        return buffer.empty();
    }

    /// @brief Returns the number of stored bytes.
    /// @return The current number of bytes.
    [[nodiscard]] constexpr size_type size() const noexcept
    {
        return buffer.size();
    }

    /// @brief Reserves storage for at least the requested number of bytes.
    /// @param new_capacity The minimum capacity to reserve.
    constexpr void reserve(size_type new_capacity)
    {
        buffer.reserve(new_capacity);
    }

    /// @brief Returns the buffer's allocated capacity.
    /// @return The number of bytes that can be stored without reallocation.
    [[nodiscard]] constexpr size_type capacity() const noexcept
    {
        return buffer.capacity();
    }

    /// @brief Returns a pointer to the stored bytes, preserving the object's constness.
    /// @return A mutable or read-only pointer, depending on the object.
    [[nodiscard]] constexpr auto data(this auto&& self) noexcept
    {
        return self.buffer.data();
    }

    /// @brief Returns an iterator to the first byte, preserving the object's constness.
    /// @return A mutable or constant iterator, depending on the object.
    [[nodiscard]] constexpr auto begin(this auto&& self) noexcept
    {
        return self.buffer.begin();
    }

    /// @brief Returns an iterator past the last byte, preserving the object's constness.
    /// @return A mutable or constant iterator, depending on the object.
    [[nodiscard]] constexpr auto end(this auto&& self) noexcept
    {
        return self.buffer.end();
    }

    /// @brief Accesses the byte at the given index without bounds checking.
    /// @param index Position of the byte; must be less than size().
    /// @return A mutable or read-only reference, depending on the object.
    [[nodiscard]] constexpr decltype(auto) operator[](this auto&& self, size_type index)
    {
        return self.buffer[index];
    }

    /// @brief Accesses the byte at the given index with bounds checking.
    /// @param index Position of the byte.
    /// @return A mutable or read-only reference, depending on the object.
    /// @throws std::out_of_range If index is not less than size().
    [[nodiscard]] constexpr decltype(auto) at(this auto&& self, size_type index)
    {
        return self.buffer.at(index);
    }

    /// @brief Accesses the first byte, e.g. a message type.
    /// @return A mutable or read-only reference, depending on the object.
    /// @pre The buffer is not empty.
    [[nodiscard]] constexpr decltype(auto) front(this auto&& self)
    {
        return self.buffer.front();
    }

    /// @brief Accesses the last byte, e.g. a trailing checksum.
    /// @return A mutable or read-only reference, depending on the object.
    /// @pre The buffer is not empty.
    [[nodiscard]] constexpr decltype(auto) back(this auto&& self)
    {
        return self.buffer.back();
    }

    /// @brief Compares buffers lexicographically by their byte contents.
    /// @param other The buffer to compare with.
    /// @return The three-way comparison result.
    constexpr auto operator<=>(const RawBuffer& other) const = default;

    /// @brief Appends one byte to a buffer.
    /// @param lhs The buffer to modify.
    /// @param data The one-byte value to append.
    /// @return A reference to the modified buffer.
    friend constexpr RawBuffer& operator+=(RawBuffer& lhs, OneByteData auto data)
    {
        lhs.push_back(data);
        return lhs;
    }

    /// @brief Appends a range of one-byte values to a buffer.
    /// @tparam Range The input range type.
    /// @param lhs The buffer to modify.
    /// @param range The range whose elements are appended.
    /// @return A reference to the modified buffer.
    template <OneByteRange Range>
    friend constexpr RawBuffer& operator+=(RawBuffer& lhs, Range&& range)
    {
        lhs.append_range(std::forward<Range>(range));
        return lhs;
    }

    /// @brief Concatenates two buffers into a new buffer with a single allocation.
    /// @param lhs The first buffer's contents.
    /// @param rhs The second buffer's contents.
    /// @return A buffer containing lhs followed by rhs.
    [[nodiscard]] friend constexpr RawBuffer operator+(const RawBuffer& lhs, const RawBuffer& rhs)
    {
        RawBuffer result;
        result.reserve(lhs.size() + rhs.size());
        result += lhs;
        result += rhs;
        return result;
    }

    /// @brief Appends rhs to a temporary lhs, so chains like `a + b + c` reuse
    /// one buffer instead of copying all bytes again at each step.
    /// @param lhs The temporary first buffer, reused for the result.
    /// @param rhs The second buffer's contents.
    /// @return A buffer containing lhs followed by rhs.
    [[nodiscard]] friend constexpr RawBuffer operator+(RawBuffer&& lhs, const RawBuffer& rhs)
    {
        lhs += rhs;
        return lhs; // returning an rvalue-reference parameter moves implicitly (C++20)
    }
};

/// @brief Formats RawBuffer values as uppercase hexadecimal bytes.
/// Each byte is written with a `0x` prefix and followed by a tab.
/// Only an empty format specifier is supported.
template <>
struct std::formatter<RawBuffer>
{
    /// @brief Formatter for a single byte, configured once with the `02X` spec.
    std::formatter<unsigned char> byte_formatter;

    /// @brief Accepts only an empty format specification.
    /// @param context The format-specification parsing context.
    /// @return An iterator at the end of the accepted specification.
    constexpr auto parse(const std::format_parse_context& context)
    {
        const auto iter = context.begin();
        if (iter != context.end() && *iter != '}') {
            throw std::format_error("RawBuffer only supports the empty format spec");
        }
        std::format_parse_context byte_spec{"02X"};
        byte_formatter.parse(byte_spec);
        return iter;
    }

    /// @brief Writes the buffer's bytes as uppercase hexadecimal text.
    /// @tparam FormatContext The output-formatting context type.
    /// @param buffer The buffer to format.
    /// @param context The output-formatting context.
    /// @return An iterator past the formatted text.
    template <typename FormatContext>
    auto format(const RawBuffer& buffer, FormatContext& context) const
    {
        auto output = context.out();
        for (const auto byte : buffer) {
            *output++ = '0';
            *output++ = 'x';
            context.advance_to(output);
            output = byte_formatter.format(std::to_integer<unsigned char>(byte), context);
            *output++ = '\t';
        }
        return output;
    }
};

/// @brief Writes a buffer's formatted representation and a newline to a stream.
/// Defined after the formatter, which it needs, so it cannot be a hidden friend.
/// @param output_stream The destination stream.
/// @param rawBuffer The buffer to write.
/// @return A reference to the destination stream.
inline std::ostream& operator<<(std::ostream& output_stream, const RawBuffer& rawBuffer)
{
    return output_stream << std::format("{}\n", rawBuffer);
}

/// @brief Returns a buffer's formatted representation as a string.
/// @param rawBuffer The buffer to convert.
/// @param header Optional non-empty text written before the buffer and a colon.
/// @return The formatted string, terminated by a newline.
[[nodiscard]] inline std::string to_string(const RawBuffer& rawBuffer, std::string_view header = {})
{
    constexpr std::size_t chars_per_byte = 5; // "0xAB\t"
    std::string result;
    result.reserve(header.size() + 2 + (chars_per_byte * rawBuffer.size()) + 1);
    if (!header.empty()) {
        std::format_to(std::back_inserter(result), "{}:\n", header);
    }
    std::format_to(std::back_inserter(result), "{}\n", rawBuffer);
    return result;
}

#endif // RAWBUFFERPROJECT_INCLUDE_RAW_BUFFER_RAW_BUFFER_HPP
