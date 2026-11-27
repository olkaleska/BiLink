#ifndef CONTROLPACKET_H
#define CONTROLPACKET_H

#include "Crc32.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>

// Попереднє оголошення тегів та шаблону ДО ControlPacket
struct BinaryFormat {};
struct TextFormat {};

template <typename FormatTag>
struct PacketSerializer;

struct ControlPacket {
    static constexpr uint8_t SYNC_BYTE_1 = 0xAA;
    static constexpr uint8_t SYNC_BYTE_2 = 0x55;
    static constexpr size_t HEADER_AND_PAYLOAD_SIZE = 12;
    static constexpr size_t FRAME_SIZE = 16;

    uint8_t sync1 = SYNC_BYTE_1;
    uint8_t sync2 = SYNC_BYTE_2;
    uint8_t version_and_flags = 0x01;
    uint8_t sequence_id = 0;

    uint16_t throttle = 1000;
    uint16_t roll = 1500;
    uint16_t pitch = 1500;
    uint16_t yaw = 1500;

    uint32_t crc32 = 0;

    std::array<uint8_t, HEADER_AND_PAYLOAD_SIZE> packHeaderAndPayload() const {
        std::array<uint8_t, HEADER_AND_PAYLOAD_SIZE> raw{};
        raw[0] = sync1;
        raw[1] = sync2;
        raw[2] = version_and_flags;
        raw[3] = sequence_id;

        writeUint16LE(raw.data() + 4, throttle);
        writeUint16LE(raw.data() + 6, roll);
        writeUint16LE(raw.data() + 8, pitch);
        writeUint16LE(raw.data() + 10, yaw);
        return raw;
    }

    void updateCrc() {
        const auto raw = packHeaderAndPayload();
        this->crc32 = Crc32::compute(raw.data(), raw.size());
    }

    bool isValid() const {
        if (sync1 != SYNC_BYTE_1 || sync2 != SYNC_BYTE_2) {
            return false;
        }

        auto in_range = [](uint16_t value) {
            return value >= 900 && value <= 2100;
        };

        if (!in_range(throttle) || !in_range(roll) || !in_range(pitch) || !in_range(yaw)) {
            return false;
        }

        const auto raw = packHeaderAndPayload();
        const uint32_t expected_crc = Crc32::compute(raw.data(), raw.size());
        return this->crc32 == expected_crc;
    }

    static std::optional<ControlPacket> deserialize(const uint8_t* buffer, size_t length) {
        if (buffer == nullptr || length != FRAME_SIZE) {
            return std::nullopt;
        }

        ControlPacket pkt;
        pkt.sync1 = buffer[0];
        pkt.sync2 = buffer[1];
        pkt.version_and_flags = buffer[2];
        pkt.sequence_id = buffer[3];

        pkt.throttle = readUint16LE(buffer + 4);
        pkt.roll     = readUint16LE(buffer + 6);
        pkt.pitch    = readUint16LE(buffer + 8);
        pkt.yaw      = readUint16LE(buffer + 10);

        pkt.crc32    = readUint32LE(buffer + 12);

        if (!pkt.isValid()) {
            return std::nullopt;
        }
        return pkt;
    }

private:
    static void writeUint16LE(uint8_t* dst, uint16_t value) {
        dst[0] = static_cast<uint8_t>(value & 0xFF);
        dst[1] = static_cast<uint8_t>((value >> 8) & 0xFF);
    }

    static void writeUint32LE(uint8_t* dst, uint32_t value) {
        dst[0] = static_cast<uint8_t>(value & 0xFF);
        dst[1] = static_cast<uint8_t>((value >> 8) & 0xFF);
        dst[2] = static_cast<uint8_t>((value >> 16) & 0xFF);
        dst[3] = static_cast<uint8_t>((value >> 24) & 0xFF);
    }

    static uint16_t readUint16LE(const uint8_t* src) {
        return static_cast<uint16_t>(src[0]) |
               (static_cast<uint16_t>(src[1]) << 8);
    }

    static uint32_t readUint32LE(const uint8_t* src) {
        return static_cast<uint32_t>(src[0]) |
               (static_cast<uint32_t>(src[1]) << 8) |
               (static_cast<uint32_t>(src[2]) << 16) |
               (static_cast<uint32_t>(src[3]) << 24);
    }

    friend struct PacketSerializer<BinaryFormat>;
};

template <>
struct PacketSerializer<BinaryFormat> {
    static std::array<uint8_t, ControlPacket::FRAME_SIZE> serialize(const ControlPacket& pkt) {
        std::array<uint8_t, ControlPacket::FRAME_SIZE> frame{};
        const auto header_and_payload = pkt.packHeaderAndPayload();

        for (size_t i = 0; i < ControlPacket::HEADER_AND_PAYLOAD_SIZE; ++i) {
            frame[i] = header_and_payload[i];
        }
        ControlPacket::writeUint32LE(frame.data() + 12, pkt.crc32);
        return frame;
    }
};

template <>
struct PacketSerializer<TextFormat> {
    static std::array<char, 96> serialize(const ControlPacket& pkt) {
        std::array<char, 96> text_buffer{};
        std::snprintf(
            text_buffer.data(),
            text_buffer.size(),
            "SEQ:%u | THR:%u ROL:%u PIT:%u YAW:%u | CRC:0x%08X",
            pkt.sequence_id,
            pkt.throttle,
            pkt.roll,
            pkt.pitch,
            pkt.yaw,
            pkt.crc32
        );
        return text_buffer;
    }
};

#endif // CONTROLPACKET_H