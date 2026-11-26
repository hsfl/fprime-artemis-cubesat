#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

// SPI transport v1: keep this namespace identical in both repositories.
namespace SpiProtocol {
constexpr std::size_t MAX_DATA_SIZE = 1024;
constexpr std::size_t HEADER_SIZE = 4;
constexpr std::size_t TRANSACTION_SIZE = HEADER_SIZE + MAX_DATA_SIZE;
enum class MessageType : std::uint8_t { NONE = 0, SPACE_PACKET = 1, TM_FRAME = 2, TC_FRAME = 3 };

// SPI packet structure: one fixed 1028-byte transaction in each direction.
// Byte offsets are zero-based; N is the payload length (0..1024).
//
// | Byte offset | Field        | Description                              |
// |-------------|--------------|------------------------------------------|
// | 0           | Magic        | 0x53                                     |
// | 1, bits 7:4 | Version      | 1                                        |
// | 1, bits 3:0 | Message type | NONE=0, SPACE_PACKET=1, TM_FRAME=2,       |
// |             |              | TC_FRAME=3                               |
// | 2..3        | Length N     | Payload bytes; unsigned 16-bit big-endian |
// | 4..(3+N)    | Payload      | N bytes; absent when N=0                 |
// | (4+N)..1027 | Padding      | Zero-filled; absent when N=1024          |
//
// The SPI header and padding are not part of the CCSDS payload.
// NONE requires N=0 and clocks out the peer's already-prepared response.
// Other message types require N=1..1024.
inline bool valid(MessageType msg_type, std::size_t size) {
    return (msg_type == MessageType::NONE && size == 0) ||
           ((msg_type == MessageType::SPACE_PACKET || msg_type == MessageType::TM_FRAME || msg_type == MessageType::TC_FRAME) &&
            size > 0 && size <= MAX_DATA_SIZE);
}
inline bool encode(std::uint8_t* wire, std::size_t capacity, MessageType msg_type,
                   const std::uint8_t* data, std::size_t size) {
    if (!wire || capacity != TRANSACTION_SIZE || !valid(msg_type, size) || (size && !data)) {
        return false;
    }
    std::memset(wire, 0, capacity);
    wire[0] = 0x53;
    wire[1] = 0x10 | static_cast<std::uint8_t>(msg_type);
    wire[2] = static_cast<std::uint8_t>(size >> 8);
    wire[3] = static_cast<std::uint8_t>(size);
    if (size) { std::memcpy(wire + HEADER_SIZE, data, size); }
    return true;
}
inline bool decode(const std::uint8_t* wire, std::size_t available, MessageType& msg_type,
                   const std::uint8_t*& data, std::size_t& size) {
    msg_type = MessageType::NONE;
    data = nullptr;
    size = 0;
    if (!wire || available != TRANSACTION_SIZE || wire[0] != 0x53 || (wire[1] >> 4) != 1) {
        return false;
    }
    const auto candidate = static_cast<MessageType>(wire[1] & 0x0f);
    const std::size_t length = (static_cast<std::size_t>(wire[2]) << 8) | wire[3];
    if (!valid(candidate, length)) { return false; }
    msg_type = candidate;
    size = length;
    data = wire + HEADER_SIZE;
    return true;
}
} // namespace SpiProtocol
