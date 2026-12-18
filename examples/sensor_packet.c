/*
 * Example: build and parse a sensor telemetry packet.
 *
 *   byte 0      : packet type (0x01)
 *   byte 1..2   : temperature, int16 big-endian, 0.01 degC per bit
 *   byte 3      : humidity, uint8, percent
 *   byte 4..6   : two 12-bit ADC samples packed MSB-first
 *   byte 7..8   : CRC-16/CCITT-FALSE over bytes 0..6, big-endian
 *
 * Runs unchanged on a PC, an STM32, an ESP32 or an AVR: the bytes on the
 * wire are identical on all of them.
 */
#include <stdio.h>

#include "bitwire.h"

#define PKT_LEN 9u

static size_t build_packet(uint8_t *out, size_t cap, int16_t temp_centi,
                           uint8_t humidity, uint16_t adc0, uint16_t adc1)
{
    bw_writer w;
    bw_bitwriter bits;
    uint8_t *adc;

    bw_writer_init(&w, out, cap);
    bw_write_u8(&w, 0x01);
    bw_write_u16_be(&w, (uint16_t)temp_centi); /* well-defined: wraps mod 2^16 */
    bw_write_u8(&w, humidity);

    adc = bw_writer_take(&w, 3u); /* reserve 3 bytes for the bit-packed part */
    if (adc) {
        bw_bits_init(&bits, adc, 3u);
        bw_bits_put(&bits, adc0, 12u);
        bw_bits_put(&bits, adc1, 12u);
    }

    bw_write_u16_be(&w, bw_crc16_ccitt(BW_CRC16_INIT, out, bw_writer_len(&w)));
    return bw_writer_ok(&w) ? bw_writer_len(&w) : 0u;
}

static int parse_packet(const uint8_t *in, size_t len)
{
    bw_reader r;
    bw_bitreader bits;
    const uint8_t *adc;
    uint8_t type, hum;
    int16_t temp;
    uint16_t crc_rx;
    uint32_t adc0, adc1;

    if (len != PKT_LEN) return -1;
    if (bw_crc16_ccitt(BW_CRC16_INIT, in, len - 2u) != bw_load_u16_be(in + len - 2u)) {
        return -2; /* corrupted */
    }

    bw_reader_init(&r, in, len);
    type = bw_read_u8(&r);
    temp = bw_u16_to_s16(bw_read_u16_be(&r));
    hum = bw_read_u8(&r);
    adc = bw_reader_take(&r, 3u);
    crc_rx = bw_read_u16_be(&r);
    if (!bw_reader_ok(&r) || adc == NULL) return -3;

    /* Read into variables first: C does not define the order in which
     * function arguments are evaluated, so two bw_bits_get() calls inside
     * one printf() could come out swapped. */
    bw_bitreader_init(&bits, adc, 3u);
    adc0 = bw_bits_get(&bits, 12u);
    adc1 = bw_bits_get(&bits, 12u);
    printf("type=0x%02X temp=%s%d.%02d C hum=%u%% adc0=%lu adc1=%lu crc=0x%04X\n",
           type, temp < 0 ? "-" : "", (temp < 0 ? -temp : temp) / 100,
           (temp < 0 ? -temp : temp) % 100, hum,
           (unsigned long)adc0, (unsigned long)adc1, crc_rx);
    return 0;
}

int main(void)
{
    uint8_t pkt[PKT_LEN];
    size_t n = build_packet(pkt, sizeof pkt, -1234, 56, 4095, 2048);
    size_t i;

    printf("packet (%u bytes):", (unsigned)n);
    for (i = 0; i < n; i++) printf(" %02X", pkt[i]);
    printf("\n");

    if (parse_packet(pkt, n) != 0) return 1;

    pkt[3] ^= 0x01u; /* flip one bit to simulate noise on the wire */
    printf("after bit-flip: parse result = %d (expected -2, CRC mismatch)\n",
           parse_packet(pkt, n));
    return 0;
}
