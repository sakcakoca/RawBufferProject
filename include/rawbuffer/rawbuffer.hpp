#ifndef RAWBUFFERPROJECT_INCLUDE_RAW_BUFFER_RAW_BUFFER_HPP
#define RAWBUFFERPROJECT_INCLUDE_RAW_BUFFER_RAW_BUFFER_HPP

#include <cstddef>
#include <format>
#include <memory>
#include <ostream>
#include <ranges>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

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

/// @brief Stores, appends, compares, and formats raw byte data.
class RawBuffer
{
private:
    using Storage = std::vector<std::byte>;
    static constexpr std::size_t INITIAL_SIZE_OF_BUFFER = 128; ///< Capacity reserved by constructors.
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

    /// @brief Constructs an empty buffer with an initial capacity reservation.
    constexpr RawBuffer()
    {
        buffer.reserve(INITIAL_SIZE_OF_BUFFER);
    }

    /// @brief Constructs a buffer containing one byte.
    /// @param data The one-byte value to store.
    constexpr explicit RawBuffer(OneByteData auto data) : RawBuffer()
    {
        *this += data;
    }

    /// @brief Constructs a buffer from a range of one-byte values.
    /// @tparam T The input range type.
    /// @param range The range whose elements are copied into the buffer.
    template <typename T>
    constexpr explicit RawBuffer(T&& range)
        requires OneByteRange<T>
        : RawBuffer()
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
    /// @pre The range must not refer to this buffer's storage. Passing this buffer itself is supported.
    template <typename T>
    constexpr void append_range(T&& range) requires OneByteRange<T>
    {
        if constexpr (std::is_same_v<std::remove_cvref_t<T>, RawBuffer>) {
            if (std::addressof(range) == this) {
                const Storage snapshot(buffer);
                buffer.append_range(snapshot);
                return;
            }
        }

        buffer.append_range(std::forward<T>(range)
            | std::views::transform([](const auto& value) {
                return static_cast<value_type>(value);
            }));
    }

    /// @brief Removes all bytes while retaining the buffer's capacity.
    constexpr void clear()
    {
        buffer.clear();
    }

    /// @brief Returns whether the buffer contains no bytes.
    [[nodiscard]] constexpr bool empty() const
    {
        return buffer.empty();
    }

    /// @brief Returns the number of stored bytes.
    /// @return The current number of bytes.
    [[nodiscard]] constexpr size_type size() const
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
    [[nodiscard]] constexpr size_type capacity() const
    {
        return buffer.capacity();
    }

    /// @brief Returns a pointer to the stored bytes.
    [[nodiscard]] constexpr pointer data() noexcept
    {
        return buffer.data();
    }

    /// @brief Returns a read-only pointer to the stored bytes.
    [[nodiscard]] constexpr const_pointer data() const noexcept
    {
        return buffer.data();
    }

    /// @brief Returns an iterator to the first byte, preserving the object's constness.
    /// @return A mutable or constant iterator, depending on the object.
    [[nodiscard]] constexpr auto begin(this auto&& self) {
        return self.buffer.begin();
    }

    /// @brief Returns an iterator past the last byte, preserving the object's constness.
    /// @return A mutable or constant iterator, depending on the object.
    [[nodiscard]] constexpr auto end(this auto&& self) {
        return self.buffer.end();
    }

    /// @brief Compares buffers lexicographically by their byte contents.
    /// @param other The buffer to compare with.
    /// @return The three-way comparison result.
    constexpr auto operator<=>(const RawBuffer& other) const = default;
};

/// @brief Appends one byte to a buffer.
/// @param lhs The buffer to modify.
/// @param data The one-byte value to append.
/// @return A reference to the modified buffer.
constexpr RawBuffer& operator+=(RawBuffer& lhs, OneByteData auto data)
{
    lhs.push_back(data);
    return lhs;
}

/// @brief Appends a range of one-byte values to a buffer.
/// @param lhs The buffer to modify.
/// @tparam Range The input range type.
/// @param range The range whose elements are appended.
/// @return A reference to the modified buffer.
template <typename Range>
constexpr RawBuffer& operator+=(RawBuffer& lhs, Range&& range)
    requires OneByteRange<Range>
{
    lhs.append_range(std::forward<Range>(range));
    return lhs;
}

/// @brief Concatenates two buffers without modifying either input.
/// @param lhs The first buffer's contents.
/// @param rhs The second buffer's contents.
/// @return A new buffer containing lhs followed by rhs.
constexpr RawBuffer operator+(const RawBuffer& lhs, const RawBuffer& rhs)
{
    RawBuffer result;
    // Use after migrating to C++26-> result.append_range(std::views::concat(lhs, rhs));
    result.append_range(lhs);
    result.append_range(rhs);
    return result;
}


/// @brief Formats RawBuffer values as uppercase hexadecimal bytes.
/// The output has a `0x` prefix, tab-separated bytes, and a trailing newline.
/// Only an empty format specifier is supported.
template <>
struct std::formatter<RawBuffer>
{
    /// @brief Accepts only an empty format specification.
    /// @param context The format-specification parsing context.
    /// @return An iterator at the end of the accepted specification.
    constexpr static auto parse(const std::format_parse_context& context)
    {
        const auto iter = context.begin();
        if (iter != context.end() && *iter != '}') {
            throw std::format_error("RawBuffer only supports the empty format spec");
        }
        return iter;
    }

    /// @brief Writes the buffer's bytes as uppercase hexadecimal text.
    /// @param buffer The buffer to format.
    /// @param context The output-formatting context.
    /// @return An iterator past the formatted text.
    static auto format(const RawBuffer& buffer, std::format_context& context)
    {
        auto output = context.out();
        for (const auto byte : buffer) {
            output = std::format_to(
                output,
                "0x{:02X}\t",
                std::to_integer<unsigned>(byte));
        }
        return std::format_to(output, "\n");
    }
};

/// @brief Writes a buffer's formatted representation to a stream.
/// @param output_stream The destination stream.
/// @param rawBuffer The buffer to write.
/// @return A reference to the destination stream.
inline std::ostream& operator<<(std::ostream& output_stream, const RawBuffer& rawBuffer)
{
    output_stream << std::format("{}", rawBuffer);
    return output_stream;
}

/// @brief Returns a buffer's formatted representation as a string.
/// @param rawBuffer The buffer to convert.
/// @param header Optional non-empty text written before the buffer and a colon.
/// @return The formatted string, including the formatter's trailing newline.
inline std::string to_string(const RawBuffer& rawBuffer, const std::string& header = "")
{
    if (!header.empty()) {
        return std::format("{}:\n{}", header, rawBuffer);
    }
    return std::format("{}", rawBuffer);
}

#endif // RAWBUFFERPROJECT_INCLUDE_RAW_BUFFER_RAW_BUFFER_HPP
