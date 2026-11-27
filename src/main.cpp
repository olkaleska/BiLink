#include <iostream>
#include <vector>
#include <cassert>
#include "ControlPacket.h"
#include "FrameParser.h"
#include "LockFreeRingBuffer.h"
#include "DualLinkArbiter.h"

int main() {
    std::cout << "=== Drone Dual-Link Communication Core Test ===\n\n";

    // 1. Формуємо пакет на передавачі
    ControlPacket tx;
    tx.sequence_id = 1;
    tx.throttle = 1650;
    tx.roll = 1520;
    tx.pitch = 1490;
    tx.yaw = 1500;
    tx.updateCrc();

    auto frame = PacketSerializer<BinaryFormat>::serialize(tx);
    std::cout << "[TX] Sent: " << PacketSerializer<TextFormat>::serialize(tx).data() << "\n";

    // 2. Імітуємо зашумлений потік байтів (сміття до і після кадру)
    std::vector<uint8_t> noisy_stream = {0x00, 0xFF, 0xAA, 0x13, 0x77}; // хибний 0xAA + шум
    noisy_stream.insert(noisy_stream.end(), frame.begin(), frame.end());
    noisy_stream.push_back(0xDE);
    noisy_stream.push_back(0xAD);

    // 3. Проганяємо потік через FSM-парсер та кладемо у Lock-Free кільцевий буфер
    FrameParser lora_parser;
    LockFreeRingBuffer<ControlPacket, 16> rx_queue;

    for (uint8_t byte : noisy_stream) {
        if (auto parsed = lora_parser.feedByte(byte)) {
            bool pushed = rx_queue.push(*parsed);
            assert(pushed);
            std::cout << "[FSM] Valid frame extracted from noisy stream!\n";
        }
    }

    // 4. Забираємо з черги та тестуємо арбітр двох каналів (LoRa + nRF24)
    DualLinkArbiter arbiter;
    auto rx_from_queue = rx_queue.pop();
    assert(rx_from_queue.has_value());

    // Першим приходить пакет по nRF24 (2.4 ГГц)
    auto accepted_1 = arbiter.processPacket(*rx_from_queue, RadioChannel::NRF24_24GHZ, -65, 100);
    assert(accepted_1.has_value());
    std::cout << "[ARBITER] Accepted SEQ " << static_cast<int>(accepted_1->sequence_id)
              << " from nRF24 (THR=" << accepted_1->throttle << ")\n";

    // Через 15 мс приходить дублікат того ж пакета по LoRa (433 МГц) -> має бути відкинутий
    auto accepted_dup = arbiter.processPacket(*rx_from_queue, RadioChannel::LORA_433MHZ, -82, 115);
    assert(!accepted_dup.has_value());
    std::cout << "[ARBITER] Duplicate SEQ 1 from LoRa ignored (duplicates="
              << arbiter.getLoRaStats().duplicate_packets << ")\n";

    // 5. Тестуємо Failsafe при глушінні обох каналів (> 500 мс тиші)
    assert(!arbiter.isFailsafeActive(300));
    assert(arbiter.isFailsafeActive(700));
    auto safe_cmd = arbiter.getSafeControl(700);
    assert(safe_cmd.throttle == 1000);
    std::cout << "[FAILSAFE] Triggered at t=700ms -> Throttle dropped to " << safe_cmd.throttle << "\n";

    std::cout << "\nAll tests passed successfully!\n";
    return 0;
}