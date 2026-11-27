#ifndef CRC32_H
#define CRC32_H

#include <array>
#include <cstddef>
#include <cstdint>

class Crc32 {
public:
    static constexpr uint32_t POLYNOMIAL = 0xEDB88320;

    static uint32_t compute(const uint8_t* data, size_t length) {
        uint32_t crc = 0xFFFFFFFF;
        for (size_t i = 0; i < length; ++i) {
            const uint8_t table_index = static_cast<uint8_t>((crc ^ data[i]) & 0xFF);
            crc = (crc >> 8) ^ getTable()[table_index];
        }
        return ~crc;
    }

private:
    // Функція повертає посилання на статичну constexpr-таблицю,
    // ініціалізовану вже після повного оголошення класу
    static const std::array<uint32_t, 256>& getTable() {
        static constexpr auto table = []() constexpr {
            std::array<uint32_t, 256> t{};
            for (uint32_t i = 0; i < 256; ++i) {
                uint32_t crc = i;
                for (int bit = 0; bit < 8; ++bit) {
                    crc = (crc & 1) ? ((crc >> 1) ^ POLYNOMIAL) : (crc >> 1);
                }
                t[i] = crc;
            }
            return t;
        }();
        return table;
    }
};

#endif // CRC32_H