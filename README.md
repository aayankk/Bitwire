# bitwire

**Portable, UB-free bit fields, byte order and packet packing for embedded C.**
One header. C99. No `malloc`. Same bytes on STM32, ESP32, AVR, RISC-V and your PC.

```c
#include "bitwire.h"

#define CTRL_MODE 4, 3                       /* bits 4..6 */
reg = bw_field_set(reg, CTRL_MODE, 5);       /* no C bit-fields */

bw_store_u32_be(buf, 0xCAFEF00D);            /* no *(uint32_t*)buf casts */
temp = bw_u16_to_s16(bw_load_u16_be(buf));   /* no union tricks */
```

## Why this exists

Bit-fields and unions are not broken: on one known toolchain, with a test
harness that pins down its bit allocation and byte order, they work fine.
The trouble starts when the same bytes cross toolchains, CPUs or languages,
for example an STM32 packet parsed on an ESP32, a Linux gateway, a Python
backend or Rust code (which has no C bit-fields at all).

| Habit | What changes between toolchains |
|---|---|
| C **bit-fields** for registers or packets | Bit order, padding and access width are implementation-defined |
| **`union`** of a bit-field struct and an integer | Type punning is allowed in C (not in C++), but the bit layout is still the compiler's choice, and byte order is the CPU's |
| `*(uint32_t *)buf` on a byte buffer | Undefined behaviour (strict aliasing); unaligned access can fault on Cortex-M0 |
| Casting a big unsigned to a signed type | Implementation-defined before C23 |

`bitwire` writes the layout down explicitly with shifts and masks, so every
C99 compiler (and a Rust port) produces the same bytes, with no
per-toolchain harness needed.

**For hardware registers**, keep the good practice of reading the native
width once, changing a copy, and writing it back once. bitwire fits that
pattern:

```c
uint32_t v = PERIPH->CTRL;          /* one native-width read  */
v = bw_field_set(v, CTRL_MODE, 5);  /* modify the copy        */
PERIPH->CTRL = v;                   /* one native-width write */
```

**Analogy:** a C bit-field is like telling a courier "put it somewhere in
the box". bitwire writes the exact shelf and slot number on every item, so
whoever opens the box finds things in the same place.

## Features

| Module | Functions |
|---|---|
| Register fields | `bw_field_get`, `bw_field_set`, `bw_field_mask`, `bw_field_fits`, `bw_sign_extend` |
| Safe signed conversion | `bw_u16_to_s16`, `bw_u32_to_s32`, `bw_u64_to_s64` |
| Endian load/store (any alignment) | `bw_load_u16/32/64_le/be`, `bw_store_…`, `bw_load_f32_le/be`, `bw_store_f32_le/be` |
| Bounds-checked packet writer/reader | `bw_writer_*`, `bw_write_u8/u16/u32/f32/bytes`, `bw_reader_*`, `bw_read_…` |
| Bit packer (MSB-first) | `bw_bits_init`, `bw_bits_put`, `bw_bitreader_init`, `bw_bits_get` |
| CRC-16/CCITT-FALSE (table-free) | `bw_crc16_ccitt` |

**Sticky errors:** once a writer or reader would overflow, it stops moving
and ignores every later call. You build a whole packet, then check
`bw_writer_ok()` once — no `if` after every line, and no buffer overrun.

## Install

Copy `include/bitwire.h` into your project. That's it.

- **CMake:** `add_subdirectory(bitwire)` then `target_link_libraries(app PRIVATE bitwire)`
- **PlatformIO:** add the repo URL to `lib_deps`
- **STM32CubeIDE / Keil / IAR / MPLAB / Arduino:** add the `include` folder to the include path

Optional: `#define BITWIRE_ASSERT(x) assert(x)` before the include to trap
programming mistakes such as a field wider than 32 bits.

## Example: sensor packet

```c
uint8_t pkt[9];
bw_writer w;
bw_writer_init(&w, pkt, sizeof pkt);

bw_write_u8(&w, 0x01);                          /* type */
bw_write_u16_be(&w, (uint16_t)temp_centi);      /* int16, big-endian */
bw_write_u8(&w, humidity);

uint8_t *adc = bw_writer_take(&w, 3);           /* two 12-bit samples */
if (adc) {
    bw_bitwriter b;
    bw_bits_init(&b, adc, 3);
    bw_bits_put(&b, adc0, 12);
    bw_bits_put(&b, adc1, 12);
}

bw_write_u16_be(&w, bw_crc16_ccitt(BW_CRC16_INIT, pkt, bw_writer_len(&w)));
if (!bw_writer_ok(&w)) { /* buffer too small */ }
```

Full build-and-parse example, including a simulated bit-flip caught by the
CRC: [`examples/sensor_packet.c`](examples/sensor_packet.c).

```
$ make example
packet (9 bytes): 01 FB 2E 38 FF F8 00 20 8C
type=0x01 temp=-12.34 C hum=56% adc0=4095 adc1=2048 crc=0x208C
after bit-flip: parse result = -2 (expected -2, CRC mismatch)
```

## Build and test

```
make test        # unit tests, -Wall -Wextra -Wpedantic -Wconversion -Werror
make sanitize    # same tests under AddressSanitizer + UBSan
make example
```

CI runs the tests on gcc and clang with sanitizers, compiles as C++, and
cross-compiles for Cortex-M0 and Cortex-M4 with `arm-none-eabi-gcc`.

## Portability notes

- Needs `<stdint.h>` exact-width types (`uint8_t` … `uint64_t`), which all
  mainstream MCU toolchains provide.
- Safe on targets where `int` is 16 bits (AVR, MSP430): every shift that can
  exceed 15 bits is done on `uint32_t`.
- Float helpers assume IEEE-754 `binary32`, true for practically every MCU.
- The bit packer works bit by bit. It is small and simple; if you pack
  megabytes per second, profile it first.

## Roadmap — good first contributions

- [ ] `bw_write_u64_*` / `bw_read_u64_*` and `f64` helpers
- [ ] LSB-first bit packer (CAN signals, some sensor formats)
- [ ] CRC-8 (SMBus, 1-Wire) and CRC-32
- [ ] COBS framing for UART
- [ ] Benchmarks on Cortex-M0/M4 (cycles and flash size)
- [ ] Rust port (`no_std`)

## License

MIT — see [LICENSE](LICENSE).
