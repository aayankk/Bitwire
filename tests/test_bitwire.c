/* Host-side unit tests for bitwire. Build: make test */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define BITWIRE_ASSERT(x) assert(x)
#include "bitwire.h"

static int g_fail = 0;
static int g_pass = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        if (cond) {                                                         \
            g_pass++;                                                       \
        } else {                                                            \
            g_fail++;                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                   \
    } while (0)

#define CTRL_EN   0, 1
#define CTRL_MODE 4, 3
#define CTRL_DIV  24, 8

static void test_fields(void)
{
    uint32_t reg = 0u;
    reg = bw_field_set(reg, CTRL_EN, 1u);
    reg = bw_field_set(reg, CTRL_MODE, 5u);
    reg = bw_field_set(reg, CTRL_DIV, 0xA5u);
    CHECK(reg == 0xA5000051u);
    CHECK(bw_field_get(reg, CTRL_MODE) == 5u);
    CHECK(bw_field_get(reg, CTRL_DIV) == 0xA5u);
    CHECK(bw_field_get(reg, CTRL_EN) == 1u);

    /* oversized value is truncated, neighbours untouched */
    reg = bw_field_set(reg, CTRL_MODE, 0xFFu);
    CHECK(bw_field_get(reg, CTRL_MODE) == 7u);
    CHECK(bw_field_get(reg, CTRL_DIV) == 0xA5u);
    CHECK(bw_field_get(reg, CTRL_EN) == 1u);

    CHECK(bw_field_fits(7u, 3u));
    CHECK(!bw_field_fits(8u, 3u));
    CHECK(bw_field_fits(0xFFFFFFFFu, 32u));

    /* full-width field */
    CHECK(bw_field_mask(0u, 32u) == 0xFFFFFFFFu);
    CHECK(bw_field_get(0xDEADBEEFu, 0u, 32u) == 0xDEADBEEFu);
    CHECK(bw_field_set(0u, 31u, 1u, 1u) == 0x80000000u);
}

static void test_sign(void)
{
    CHECK(bw_sign_extend(0x7FFu, 12u) == 2047);
    CHECK(bw_sign_extend(0x800u, 12u) == -2048);
    CHECK(bw_sign_extend(0xFFFu, 12u) == -1);
    CHECK(bw_sign_extend(0xFFFFF001u, 12u) == 1); /* high bits ignored */
    CHECK(bw_sign_extend(0x80000000u, 32u) == INT32_MIN);
    CHECK(bw_sign_extend(1u, 1u) == -1);

    CHECK(bw_u16_to_s16(0x8000u) == INT16_MIN);
    CHECK(bw_u16_to_s16(0xFFFFu) == -1);
    CHECK(bw_u16_to_s16(0x7FFFu) == INT16_MAX);
    CHECK(bw_u32_to_s32(0x80000000u) == INT32_MIN);
    CHECK(bw_u32_to_s32(0xFFFFFFFEu) == -2);
    CHECK(bw_u64_to_s64(0x8000000000000000ull) == INT64_MIN);
    CHECK(bw_u64_to_s64(0xFFFFFFFFFFFFFFFFull) == -1);
}

static void test_endian(void)
{
    uint8_t b[8];
    static const uint8_t le32[4] = {0x78, 0x56, 0x34, 0x12};
    static const uint8_t be32[4] = {0x12, 0x34, 0x56, 0x78};
    static const uint8_t be64[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    uint8_t unaligned[9];

    bw_store_u32_le(b, 0x12345678u);
    CHECK(memcmp(b, le32, 4) == 0);
    bw_store_u32_be(b, 0x12345678u);
    CHECK(memcmp(b, be32, 4) == 0);
    CHECK(bw_load_u32_le(le32) == 0x12345678u);
    CHECK(bw_load_u32_be(be32) == 0x12345678u);

    bw_store_u16_le(b, 0xBEEFu);
    CHECK(b[0] == 0xEF && b[1] == 0xBE);
    CHECK(bw_load_u16_be(b) == 0xEFBEu);

    CHECK(bw_load_u64_be(be64) == 0x0102030405060708ull);
    bw_store_u64_le(b, 0x0102030405060708ull);
    CHECK(b[0] == 8 && b[7] == 1);
    CHECK(bw_load_u64_le(b) == 0x0102030405060708ull);

    /* unaligned access must work */
    bw_store_u32_be(unaligned + 1, 0xCAFEF00Du);
    CHECK(bw_load_u32_be(unaligned + 1) == 0xCAFEF00Du);

    bw_store_f32_le(b, 1.5f);
    CHECK(bw_load_u32_le(b) == 0x3FC00000u);
    CHECK(bw_load_f32_le(b) == 1.5f);
    bw_store_f32_be(b, -2.0f);
    CHECK(bw_load_f32_be(b) == -2.0f);
}

static void test_writer_reader(void)
{
    uint8_t buf[8];
    bw_writer w;
    bw_reader r;
    uint8_t tail[2];

    bw_writer_init(&w, buf, sizeof buf);
    bw_write_u8(&w, 0xAA);
    bw_write_u16_be(&w, 0x0102);
    bw_write_u32_le(&w, 0xDEADBEEFu);
    CHECK(bw_writer_ok(&w));
    CHECK(bw_writer_len(&w) == 7u);

    bw_write_u16_le(&w, 0x1111); /* 7 + 2 > 8 -> overflow */
    CHECK(!bw_writer_ok(&w));
    CHECK(bw_writer_len(&w) == 7u); /* cursor did not move */
    bw_write_u8(&w, 0x55);          /* sticky: even a fitting write is ignored */
    CHECK(bw_writer_len(&w) == 7u);

    bw_reader_init(&r, buf, 7u);
    CHECK(bw_read_u8(&r) == 0xAA);
    CHECK(bw_read_u16_be(&r) == 0x0102);
    CHECK(bw_read_u32_le(&r) == 0xDEADBEEFu);
    CHECK(bw_reader_ok(&r));
    CHECK(bw_reader_remaining(&r) == 0u);
    bw_read_bytes(&r, tail, sizeof tail);
    CHECK(!bw_reader_ok(&r));
    CHECK(bw_read_u8(&r) == 0u);

    /* zero-capacity writer */
    bw_writer_init(&w, NULL, 0u);
    CHECK(bw_writer_ok(&w));
    bw_write_u8(&w, 1);
    CHECK(!bw_writer_ok(&w));
}

static void test_bits(void)
{
    uint8_t buf[3];
    bw_bitwriter bw;
    bw_bitreader br;

    bw_bits_init(&bw, buf, sizeof buf);
    bw_bits_put(&bw, 0xABCu, 12u);
    bw_bits_put(&bw, 0x123u, 12u);
    CHECK(bw_bits_ok(&bw));
    CHECK(bw_bits_len_bytes(&bw) == 3u);
    CHECK(buf[0] == 0xAB && buf[1] == 0xC1 && buf[2] == 0x23);

    bw_bits_put(&bw, 1u, 1u); /* no room */
    CHECK(!bw_bits_ok(&bw));

    bw_bitreader_init(&br, buf, sizeof buf);
    CHECK(bw_bits_get(&br, 12u) == 0xABCu);
    CHECK(bw_bits_get(&br, 4u) == 0x1u);
    CHECK(bw_bits_get(&br, 8u) == 0x23u);
    CHECK(bw_bitreader_ok(&br));
    CHECK(bw_bits_get(&br, 1u) == 0u);
    CHECK(!bw_bitreader_ok(&br));

    /* mixed widths, round trip */
    {
        uint8_t b2[8];
        bw_bits_init(&bw, b2, sizeof b2);
        bw_bits_put(&bw, 1u, 1u);
        bw_bits_put(&bw, 5u, 3u);
        bw_bits_put(&bw, 0xFFFFFFFFu, 32u);
        bw_bits_put(&bw, 0x15u, 5u);
        CHECK(bw_bits_ok(&bw));
        CHECK(bw_bits_len_bytes(&bw) == 6u);
        bw_bitreader_init(&br, b2, bw_bits_len_bytes(&bw));
        CHECK(bw_bits_get(&br, 1u) == 1u);
        CHECK(bw_bits_get(&br, 3u) == 5u);
        CHECK(bw_bits_get(&br, 32u) == 0xFFFFFFFFu);
        CHECK(bw_bits_get(&br, 5u) == 0x15u);
        CHECK(bw_bitreader_ok(&br));
    }
}

static void test_crc(void)
{
    static const char msg[] = "123456789";
    uint16_t crc = bw_crc16_ccitt(BW_CRC16_INIT, msg, 9u);
    uint16_t part;
    CHECK(crc == 0x29B1u);
    part = bw_crc16_ccitt(BW_CRC16_INIT, msg, 4u);
    part = bw_crc16_ccitt(part, msg + 4, 5u);
    CHECK(part == 0x29B1u);
    CHECK(bw_crc16_ccitt(BW_CRC16_INIT, msg, 0u) == 0xFFFFu);
}

int main(void)
{
    test_fields();
    test_sign();
    test_endian();
    test_writer_reader();
    test_bits();
    test_crc();
    printf("bitwire: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
