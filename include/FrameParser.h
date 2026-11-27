// Скінченний автомат

#ifndef FRAMEPARSER_H
#define FRAMEPARSER_H

#include "ControlPacket.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

class FrameParser {
public:
    enum class State : uint8_t {
        WAIT_SYNC_1,
        WAIT_SYNC_2,
        COLLECT_PAYLOAD
    };

    // Подає один байт із потоку (UART/SPI) і повертає пакет, коли зібрано валідний кадр
    std::optional<ControlPacket> feedByte(uint8_t byte) {
        switch (state_) {
            case State::WAIT_SYNC_1:
                if (byte == ControlPacket::SYNC_BYTE_1) {
                    buffer_[0] = byte;
                    state_ = State::WAIT_SYNC_2;
                }
                break;

            case State::WAIT_SYNC_2:
                if (byte == ControlPacket::SYNC_BYTE_2) {
                    buffer_[1] = byte;
                    index_ = 2;
                    state_ = State::COLLECT_PAYLOAD;
                } else if (byte == ControlPacket::SYNC_BYTE_1) {
                    // Залишаємось у WAIT_SYNC_2, якщо прийшов повторний 0xAA
                    buffer_[0] = byte;
                } else {
                    reset();
                }
                break;

            case State::COLLECT_PAYLOAD:
                buffer_[index_++] = byte;
                if (index_ == ControlPacket::FRAME_SIZE) {
                    auto packet = ControlPacket::deserialize(buffer_.data(), buffer_.size());
                    reset();
                    return packet;
                }
                break;
        }
        return std::nullopt;
    }

    void reset() {
        state_ = State::WAIT_SYNC_1;
        index_ = 0;
    }

    State getState() const { return state_; }

private:
    State state_ = State::WAIT_SYNC_1;
    std::array<uint8_t, ControlPacket::FRAME_SIZE> buffer_{};
    size_t index_ = 0;
};

#endif // FRAMEPARSER_H