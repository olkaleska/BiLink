// вибираєм кращий

#ifndef DUALLINKARBITER_H
#define DUALLINKARBITER_H

#include "ControlPacket.h"
#include <cstdint>
#include <optional>

enum class RadioChannel : uint8_t {
    LORA_433MHZ = 0,
    NRF24_24GHZ = 1
};

struct ChannelStats {
    uint32_t valid_packets = 0;
    uint32_t duplicate_packets = 0;
    uint32_t late_packets = 0;
    int16_t last_rssi_dbm = -120;
    uint32_t last_rx_time_ms = 0;
};

class DualLinkArbiter {
public:
    static constexpr uint32_t FAILSAFE_TIMEOUT_MS = 500;

    // Обробляє валідний пакет із будь-якого з двох радіоканалів
    std::optional<ControlPacket> processPacket(
        const ControlPacket& packet,
        RadioChannel channel,
        int16_t rssi_dbm,
        uint32_t now_ms
    ) {
        auto& stats = (channel == RadioChannel::LORA_433MHZ) ? lora_stats_ : nrf_stats_;
        stats.last_rssi_dbm = rssi_dbm;
        stats.last_rx_time_ms = now_ms;

        if (!has_received_first_) {
            has_received_first_ = true;
            last_sequence_id_ = packet.sequence_id;
            last_valid_packet_ = packet;
            last_any_rx_ms_ = now_ms;
            stats.valid_packets++;
            return packet;
        }

        // Знакова різниця по колу для uint8_t (обробляє переповнення 255 -> 0)
        const int8_t seq_diff = static_cast<int8_t>(packet.sequence_id - last_sequence_id_);

        if (seq_diff > 0) {
            last_sequence_id_ = packet.sequence_id;
            last_valid_packet_ = packet;
            last_any_rx_ms_ = now_ms;
            stats.valid_packets++;
            return packet;
        } else if (seq_diff == 0) {
            stats.duplicate_packets++;
            return std::nullopt; // Дублікат із паралельного каналу
        } else {
            stats.late_packets++;
            return std::nullopt; // Запізнілий пакет
        }
    }

    // Перевірка втрати зв'язку за обома каналами
    bool isFailsafeActive(uint32_t now_ms) const {
        if (!has_received_first_) {
            return true;
        }
        return (now_ms - last_any_rx_ms_) > FAILSAFE_TIMEOUT_MS;
    }

    // Повертає безпечний стан керування (або останній валідний, або аварійну посадку)
    ControlPacket getSafeControl(uint32_t now_ms) const {
        if (isFailsafeActive(now_ms)) {
            ControlPacket failsafe_pkt{};
            failsafe_pkt.throttle = 1000; // Мінімальний газ
            failsafe_pkt.roll = 1500;
            failsafe_pkt.pitch = 1500;
            failsafe_pkt.yaw = 1500;
            return failsafe_pkt;
        }
        return last_valid_packet_;
    }

    const ChannelStats& getLoRaStats() const { return lora_stats_; }
    const ChannelStats& getNrfStats() const { return nrf_stats_; }

private:
    bool has_received_first_ = false;
    uint8_t last_sequence_id_ = 0;
    uint32_t last_any_rx_ms_ = 0;
    ControlPacket last_valid_packet_{};

    ChannelStats lora_stats_{};
    ChannelStats nrf_stats_{};
};

#endif // DUALLINKARBITER_H