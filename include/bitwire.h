/*
 * bitwire.h - portable, UB-free bit fields, byte order and packet packing
 *             for embedded C.
 *
 * Header-only, C99, no malloc, no dependencies beyond <stdint.h>,
 * <stddef.h>, <stdbool.h> and <string.h>.
 *
 * Why: C bit-fields, unions and pointer casts like *(uint32_t *)buf have
 * layout, endianness, alignment and aliasing behaviour that changes between
 * compilers, optimisation levels and CPUs. bitwire replaces them with plain
 * shifts and masks that produce the same bytes everywhere.
 *
 * SPDX-License-Identifier: MIT
 * https://github.com/YOUR-USERNAME/bitwire
 */
#ifndef BITWIRE_H
#define BITWIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define BITWIRE_VERSION_MAJOR 0
#define BITWIRE_VERSION_MINOR 1
#define BITWIRE_VERSION_PATCH 0

/* Define BITWIRE_ASSERT(x) before including (e.g. to assert(x)) to catch
 * programming errors such as a field wider than 32 bits. Default: no-op. */
#ifndef BITWIRE_ASSERT
#define BITWIRE_ASSERT(x) ((void)0)
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ======================================================================
 * 1. Register / integer bit fields (replaces C bit-fields)
 *
 *    Describe a field as "shift, width", e.g.
 *        #define CTRL_MODE   4, 3    // bits 4..6
 *        mode = bw_field_get(reg, CTRL_MODE);
 *        reg  = bw_field_set(reg, CTRL_MODE, 5);
 *
 *    Preconditions: 1 <= width <= 32, shift + width <= 32.
 * ====================================================================== */

static inline uint32_t bw_field_mask(unsigned shift, unsigned width)
{
    BITWIRE_ASSERT(width >= 1u && width <= 32u && shift + width <= 32u);
    return (0xFFFFFFFFu >> (32u - width)) << shift;
}

static inline uint32_t bw_field_get(uint32_t reg, unsigned shift, unsigned width)
{
    BITWIRE_ASSERT(width >= 1u && width <= 32u && shift + width <= 32u);
    return (reg >> shift) & (0xFFFFFFFFu >> (32u - width));
}

/* Returns reg with the field replaced. Extra high bits of value are dropped;
 * use bw_field_fits() first if you want to detect that. */
static inline uint32_t bw_field_set(uint32_t reg, unsigned shift, unsigned width,
                                    uint32_t value)
{
    uint32_t mask = bw_field_mask(shift, width);
    return (reg & ~mask) | ((value << shift) & mask);
}

static inline bool bw_field_fits(uint32_t value, unsigned width)
{
    BITWIRE_ASSERT(width >= 1u && width <= 32u);
    return width >= 32u || value <= (0xFFFFFFFFu >> (32u - width));
}

/* Sign-extend the low `width` bits of value (e.g. a 12-bit two's complement
 * ADC reading) without implementation-defined behaviour. */
static inline int32_t bw_sign_extend(uint32_t value, unsigned width)
{
    uint32_t m, sign;
    BITWIRE_ASSERT(width >= 1u && width <= 32u);
    m = 0xFFFFFFFFu >> (32u - width);
    value &= m;
    sign = (uint32_t)1u << (width - 1u); /* cast: int is 16-bit on AVR/MSP430 */
    if ((value & sign) == 0u) {
        return (int32_t)value;
    }
    /* negative: -(2^width - value) computed in range */
    return -(int32_t)((m - value)) - 1;
}

/* ======================================================================
 * 2. Unsigned <-> signed without implementation-defined casts
 * ====================================================================== */

static inline int16_t bw_u16_to_s16(uint16_t u)
{
    return (u <= 0x7FFFu) ? (int16_t)u
                          : (int16_t)(-(int32_t)(uint16_t)~u - 1);
}

static inline int32_t bw_u32_to_s32(uint32_t u)
{
    return (u <= 0x7FFFFFFFu) ? (int32_t)u : -(int32_t)(~u) - 1;
}

static inline int64_t bw_u64_to_s64(uint64_t u)
{
    return (u <= 0x7FFFFFFFFFFFFFFFull) ? (int64_t)u : -(int64_t)(~u) - 1;
}

/* ======================================================================
 * 3. Endian-safe load / store on byte buffers
 *    Works on any alignment and any CPU byte order.
 * ====================================================================== */

static inline uint16_t bw_load_u16_le(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8));
}
static inline uint16_t bw_load_u16_be(const uint8_t *p)
{
    return (uint16_t)((uint16_t)((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}
static inline uint32_t bw_load_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint32_t bw_load_u32_be(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
static inline uint64_t bw_load_u64_le(const uint8_t *p)
{
    return (uint64_t)bw_load_u32_le(p) | ((uint64_t)bw_load_u32_le(p + 4) << 32);
}
static inline uint64_t bw_load_u64_be(const uint8_t *p)
{
    return ((uint64_t)bw_load_u32_be(p) << 32) | (uint64_t)bw_load_u32_be(p + 4);
}

static inline void bw_store_u16_le(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}
static inline void bw_store_u16_be(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xFFu);
}
static inline void bw_store_u32_le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}
static inline void bw_store_u32_be(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}
static inline void bw_store_u64_le(uint8_t *p, uint64_t v)
{
    bw_store_u32_le(p, (uint32_t)(v & 0xFFFFFFFFu));
    bw_store_u32_le(p + 4, (uint32_t)(v >> 32));
}
static inline void bw_store_u64_be(uint8_t *p, uint64_t v)
{
    bw_store_u32_be(p, (uint32_t)(v >> 32));
    bw_store_u32_be(p + 4, (uint32_t)(v & 0xFFFFFFFFu));
}

/* IEEE-754 float helpers (assumes the target uses IEEE-754 binary32,
 * which is true for practically every MCU with an FPU or soft-float). */
static inline float bw_load_f32_le(const uint8_t *p)
{
    uint32_t u = bw_load_u32_le(p);
    float f;
    memcpy(&f, &u, sizeof f);
    return f;
}
static inline float bw_load_f32_be(const uint8_t *p)
{
    uint32_t u = bw_load_u32_be(p);
    float f;
    memcpy(&f, &u, sizeof f);
    return f;
}
static inline void bw_store_f32_le(uint8_t *p, float f)
{
    uint32_t u;
    memcpy(&u, &f, sizeof u);
    bw_store_u32_le(p, u);
}
static inline void bw_store_f32_be(uint8_t *p, float f)
{
    uint32_t u;
    memcpy(&u, &f, sizeof u);
    bw_store_u32_be(p, u);
}

/* ======================================================================
 * 4. Bounds-checked byte writer / reader (for building and parsing packets)
 *
 *    Errors are "sticky": once a write or read would overflow, the cursor
 *    stops moving, every later call does nothing, and *_ok() returns false.
 *    So you can write a whole packet and check once at the end.
 * ====================================================================== */

typedef struct {
    uint8_t *buf;
    size_t cap;
    size_t pos;
    bool err;
} bw_writer;

typedef struct {
    const uint8_t *buf;
    size_t len;
    size_t pos;
    bool err;
} bw_reader;

static inline void bw_writer_init(bw_writer *w, uint8_t *buf, size_t cap)
{
    w->buf = buf;
    w->cap = cap;
    w->pos = 0u;
    w->err = (buf == NULL && cap != 0u);
}
static inline bool bw_writer_ok(const bw_writer *w) { return !w->err; }
static inline size_t bw_writer_len(const bw_writer *w) { return w->pos; }

/* Reserve n bytes; returns pointer to them or NULL (and sets err). */
static inline uint8_t *bw_writer_take(bw_writer *w, size_t n)
{
    uint8_t *p;
    if (w->err || n > w->cap - w->pos) {
        w->err = true;
        return NULL;
    }
    p = w->buf + w->pos;
    w->pos += n;
    return p;
}

static inline void bw_write_u8(bw_writer *w, uint8_t v)
{
    uint8_t *p = bw_writer_take(w, 1u);
    if (p) p[0] = v;
}
static inline void bw_write_u16_le(bw_writer *w, uint16_t v)
{
    uint8_t *p = bw_writer_take(w, 2u);
    if (p) bw_store_u16_le(p, v);
}
static inline void bw_write_u16_be(bw_writer *w, uint16_t v)
{
    uint8_t *p = bw_writer_take(w, 2u);
    if (p) bw_store_u16_be(p, v);
}
static inline void bw_write_u32_le(bw_writer *w, uint32_t v)
{
    uint8_t *p = bw_writer_take(w, 4u);
    if (p) bw_store_u32_le(p, v);
}
static inline void bw_write_u32_be(bw_writer *w, uint32_t v)
{
    uint8_t *p = bw_writer_take(w, 4u);
    if (p) bw_store_u32_be(p, v);
}
static inline void bw_write_f32_le(bw_writer *w, float v)
{
    uint8_t *p = bw_writer_take(w, 4u);
    if (p) bw_store_f32_le(p, v);
}
static inline void bw_write_bytes(bw_writer *w, const void *src, size_t n)
{
    uint8_t *p = bw_writer_take(w, n);
    if (p && n) memcpy(p, src, n);
}

static inline void bw_reader_init(bw_reader *r, const uint8_t *buf, size_t len)
{
    r->buf = buf;
    r->len = len;
    r->pos = 0u;
    r->err = (buf == NULL && len != 0u);
}
static inline bool bw_reader_ok(const bw_reader *r) { return !r->err; }
static inline size_t bw_reader_remaining(const bw_reader *r)
{
    return r->err ? 0u : r->len - r->pos;
}

/* Consume n bytes; returns pointer to them or NULL (and sets err). */
static inline const uint8_t *bw_reader_take(bw_reader *r, size_t n)
{
    const uint8_t *p;
    if (r->err || n > r->len - r->pos) {
        r->err = true;
        return NULL;
    }
    p = r->buf + r->pos;
    r->pos += n;
    return p;
}

/* Readers return 0 on error; check bw_reader_ok() at the end. */
static inline uint8_t bw_read_u8(bw_reader *r)
{
    const uint8_t *p = bw_reader_take(r, 1u);
    return p ? p[0] : 0u;
}
static inline uint16_t bw_read_u16_le(bw_reader *r)
{
    const uint8_t *p = bw_reader_take(r, 2u);
    return p ? bw_load_u16_le(p) : 0u;
}
static inline uint16_t bw_read_u16_be(bw_reader *r)
{
    const uint8_t *p = bw_reader_take(r, 2u);
    return p ? bw_load_u16_be(p) : 0u;
}
static inline uint32_t bw_read_u32_le(bw_reader *r)
{
    const uint8_t *p = bw_reader_take(r, 4u);
    return p ? bw_load_u32_le(p) : 0u;
}
static inline uint32_t bw_read_u32_be(bw_reader *r)
{
    const uint8_t *p = bw_reader_take(r, 4u);
    return p ? bw_load_u32_be(p) : 0u;
}
static inline float bw_read_f32_le(bw_reader *r)
{
    const uint8_t *p = bw_reader_take(r, 4u);
    return p ? bw_load_f32_le(p) : 0.0f;
}
static inline void bw_read_bytes(bw_reader *r, void *dst, size_t n)
{
    const uint8_t *p = bw_reader_take(r, n);
    if (p && n) memcpy(dst, p, n);
}

/* ======================================================================
 * 5. Bit-level packer / unpacker (MSB-first, like most wire protocols)
 *
 *    Pack odd-sized fields tightly, e.g. two 12-bit ADC samples in 3 bytes:
 *        bw_bitwriter bw; bw_bits_init(&bw, buf, sizeof buf);
 *        bw_bits_put(&bw, 0xABC, 12);
 *        bw_bits_put(&bw, 0x123, 12);   // buf = AB C1 23
 *
 *    The same sticky-error rule as the byte writer applies.
 * ====================================================================== */

typedef struct {
    uint8_t *buf;
    size_t cap_bits;
    size_t pos_bits;
    bool err;
} bw_bitwriter;

typedef struct {
    const uint8_t *buf;
    size_t len_bits;
    size_t pos_bits;
    bool err;
} bw_bitreader;

static inline void bw_bits_init(bw_bitwriter *w, uint8_t *buf, size_t cap_bytes)
{
    w->buf = buf;
    w->cap_bits = cap_bytes * 8u;
    w->pos_bits = 0u;
    w->err = (buf == NULL && cap_bytes != 0u);
    if (buf && cap_bytes) memset(buf, 0, cap_bytes);
}
static inline bool bw_bits_ok(const bw_bitwriter *w) { return !w->err; }
/* Bytes used so far, rounding a partial last byte up. */
static inline size_t bw_bits_len_bytes(const bw_bitwriter *w)
{
    return (w->pos_bits + 7u) / 8u;
}

/* Write the low nbits (1..32) of value, most significant bit first. */
static inline void bw_bits_put(bw_bitwriter *w, uint32_t value, unsigned nbits)
{
    unsigned i;
    BITWIRE_ASSERT(nbits >= 1u && nbits <= 32u);
    if (w->err || nbits == 0u || nbits > 32u ||
        (size_t)nbits > w->cap_bits - w->pos_bits) {
        w->err = true;
        return;
    }
    for (i = nbits; i-- > 0u;) {
        size_t byte = w->pos_bits / 8u;
        unsigned off = 7u - (unsigned)(w->pos_bits % 8u);
        uint8_t bit = (uint8_t)(1u << off);
        if ((value >> i) & 1u) {
            w->buf[byte] = (uint8_t)(w->buf[byte] | bit);
        } else {
            w->buf[byte] = (uint8_t)(w->buf[byte] & (uint8_t)~bit);
        }
        w->pos_bits++;
    }
}

static inline void bw_bitreader_init(bw_bitreader *r, const uint8_t *buf, size_t len_bytes)
{
    r->buf = buf;
    r->len_bits = len_bytes * 8u;
    r->pos_bits = 0u;
    r->err = (buf == NULL && len_bytes != 0u);
}
static inline bool bw_bitreader_ok(const bw_bitreader *r) { return !r->err; }

/* Read nbits (1..32), most significant bit first. Returns 0 on error. */
static inline uint32_t bw_bits_get(bw_bitreader *r, unsigned nbits)
{
    uint32_t v = 0u;
    unsigned i;
    BITWIRE_ASSERT(nbits >= 1u && nbits <= 32u);
    if (r->err || nbits == 0u || nbits > 32u ||
        (size_t)nbits > r->len_bits - r->pos_bits) {
        r->err = true;
        return 0u;
    }
    for (i = 0u; i < nbits; i++) {
        size_t byte = r->pos_bits / 8u;
        unsigned off = 7u - (unsigned)(r->pos_bits % 8u);
        v = (v << 1) | (uint32_t)((r->buf[byte] >> off) & 1u);
        r->pos_bits++;
    }
    return v;
}

/* ======================================================================
 * 6. CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF, no reflection)
 *    Table-free so it costs almost no flash. Check value for the ASCII
 *    string "123456789" is 0x29B1.
 *    To checksum in pieces: crc = bw_crc16_ccitt(0xFFFF, a, na);
 *                           crc = bw_crc16_ccitt(crc,    b, nb);
 * ====================================================================== */

static inline uint16_t bw_crc16_ccitt(uint16_t crc, const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    while (len--) {
        unsigned b;
        crc = (uint16_t)(crc ^ (uint16_t)((uint16_t)*p++ << 8));
        for (b = 0u; b < 8u; b++) {
            crc = (crc & 0x8000u) ? (uint16_t)((uint16_t)(crc << 1) ^ 0x1021u)
                                  : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

#define BW_CRC16_INIT 0xFFFFu

#ifdef __cplusplus
}
#endif

#endif /* BITWIRE_H */
