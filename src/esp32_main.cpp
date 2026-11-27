#ifdef ARDUINO

#include <Arduino.h>
#include "ControlPacket.h"
#include "FrameParser.h"
#include "LockFreeRingBuffer.h"
#include "DualLinkArbiter.h"
#include "HalRadioInterface.h"

struct TaggedPacket {
    ControlPacket packet;
    RadioChannel source;
    int16_t rssi_dbm;
};

// Безблокувальна черга між ядром радіозв'язку (Core 0) та ядром керування (Core 1)
static LockFreeRingBuffer<TaggedPacket, 32> g_rx_ring_buffer;
static DualLinkArbiter g_link_arbiter;

static FrameParser g_lora_parser;
static FrameParser g_nrf_parser;

// Задача Core 0: Прийом сирих байтів з апаратних інтерфейсів LoRa (Serial2) та nRF24
void radioRxTask(void* pvParameters) {
    (void)pvParameters;
    Serial2.begin(115200, SERIAL_8N1, Esp32Pinout::LORA_RX_PIN, Esp32Pinout::LORA_TX_PIN);

    for (;;) {
        // 1. Вичитування потоку з LoRa 433 МГц (UART2)
        while (Serial2.available() > 0) {
            const uint8_t byte = static_cast<uint8_t>(Serial2.read());
            if (auto pkt = g_lora_parser.feedByte(byte)) {
                g_rx_ring_buffer.push(TaggedPacket{*pkt, RadioChannel::LORA_433MHZ, -85});
            }
        }

        // 2. Вичитування потоку з nRF24L01+ 2.4 ГГц (SPI FIFO)
        // Тут у бойовій прошивці підключається драйвер RF24 / SPI
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

// Задача Core 1: Дедуплікація каналів, Failsafe та видача керування (200 Гц)
void flightControlTask(void* pvParameters) {
    (void)pvParameters;

    for (;;) {
        const uint32_t now_ms = millis();

        while (auto item = g_rx_ring_buffer.pop()) {
            auto accepted = g_link_arbiter.processPacket(
                item->packet,
                item->source,
                item->rssi_dbm,
                now_ms
            );

            if (accepted.has_value()) {
                // Передача валідної команди на польотний контролер (CRSF / PWM)
                Serial.printf("[ACTIVE] CH:%d SEQ:%u THR:%u\n",
                              static_cast<int>(item->source),
                              accepted->sequence_id,
                              accepted->throttle);
            }
        }

        // Перевірка втрати зв'язку за обома частотами
        if (g_link_arbiter.isFailsafeActive(now_ms)) {
            const ControlPacket safe = g_link_arbiter.getSafeControl(now_ms);
            // Переведення двигунів у безпечний режим (safe.throttle == 1000)
            (void)safe;
        }

        vTaskDelay(pdMS_TO_TICKS(5)); // Цикл 200 Гц
    }
}

void setup() {
    Serial.begin(115200);

    // Закріплюємо задачі за різними фізичними ядрами ESP32 (SPSC без м'ютексів)
    xTaskCreatePinnedToCore(radioRxTask, "RadioRxTask", 4096, nullptr, 2, nullptr, 0);
    xTaskCreatePinnedToCore(flightControlTask, "FlightCtrlTask", 4096, nullptr, 3, nullptr, 1);
}

void loop() {
    // Основний loop порожній — усе працює у FreeRTOS задачах
    vTaskDelay(pdMS_TO_TICKS(1000));
}

#endif // ARDUINO