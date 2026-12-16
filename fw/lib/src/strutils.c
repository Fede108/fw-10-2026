#include "strutils.h"

uint8_t str_crc8_update(uint8_t crc, const uint8_t *data, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
    }
    return crc;
}

uint8_t str_crc8(const uint8_t *data, size_t len)
{
    return str_crc8_update(STR_CRC8_INIT, data, len);
}

/*uint8_t str_crc8(uint8_t *c, const uint8_t *data, size_t len)
{
    //uint8_t crc = STR_CRC8_INIT;
    uint8_t crc = *c;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++) {
            if (crc & 0x80)
                crc = (uint8_t)((crc << 1) ^ 0x07);
            else
                crc <<= 1;
        }
    }
    return crc;
}*/
