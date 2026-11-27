#ifndef HALRADIOINTERFACE_H
#define HALRADIOINTERFACE_H

#include "DualLinkArbiter.h"
#include <cstddef>
#include <cstdint>

// Конфігурація апаратних пінів ESP32 (VSPI + UART2)
struct Esp32Pinout {
    // SX1278 / E32 LoRa 433 МГц (UART2)
    static constexpr uint8_t LORA_RX_PIN = 16;
    static constexpr uint8_t LORA_TX_PIN = 17;
    static constexpr uint8_t LORA_AUX_PIN = 4;

    // nRF24L01+ 2.4 ГГц (VSPI)
    static constexpr uint8_t NRF_CE_PIN   = 22;
    static constexpr uint8_t NRF_CSN_PIN  = 21;
    static constexpr uint8_t NRF_SCK_PIN  = 18;
    static constexpr uint8_t NRF_MISO_PIN = 19;
    static constexpr uint8_t NRF_MOSI_PIN = 23;
    static constexpr uint8_t NRF_IRQ_PIN  = 27; // Апаратне переривання при прийомі пакета
};

// Абстрактний інтерфейс апаратного радіомодуля (HAL)
class IRadioTransceiver {
public:
    virtual ~IRadioTransceiver() = default;

    virtual bool init() = 0;
    virtual size_t availableBytes() = 0;
    virtual uint8_t readByte() = 0;
    virtual int16_t getLastRssiDbm() const = 0;
    virtual RadioChannel getChannelType() const = 0;
};

#endif // HALRADIOINTERFACE_H