#ifndef A8PICOCART_SDX_OSS_H
#define A8PICOCART_SDX_OSS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
	SDX_OSS_PROFILE_MAX = 28,  /* Two 8.3 names with CRLF. */
	SDX_64_ROM_SIZE = 64 * 1024,
	SDX_128_ROM_SIZE = 128 * 1024,
	OSS_ROM_SIZE = 16 * 1024,
	OSS_PAGE_SIZE = 4 * 1024,
	STANDARD_8_ROM_SIZE = 8 * 1024,
	STANDARD_16_ROM_SIZE = 16 * 1024,
	WILLIAMS_32_ROM_SIZE = 32 * 1024,
	SDX_OSS_RAM_SIZE = SDX_128_ROM_SIZE + WILLIAMS_32_ROM_SIZE,
	OSS_DISABLED = 0xff
};

typedef struct {
	char primary[13];
	char secondary[13];
} SdxOssProfile;

bool sdx_oss_parse_profile(const char *data, size_t size, SdxOssProfile *profile);
uint32_t sdx_oss_car_type(const uint8_t header[16]);
bool sdx_oss_checksum_ok(const uint8_t header[16], const uint8_t *rom, size_t size);
/* On-disk payload size for a standard secondary, or zero for other types. */
size_t sdx_oss_standard_rom_size(uint32_t type);
typedef enum {
	SDX_SECONDARY_OK, SDX_SECONDARY_UNSUPPORTED, SDX_SECONDARY_TOO_LARGE
} SdxSecondaryStatus;
SdxSecondaryStatus sdx_oss_check_secondary(uint32_t type, size_t sdx_size, size_t *size);

typedef enum { SDX_VISIBLE, OSS_VISIBLE, BOTH_HIDDEN } SdxOssMode;

typedef struct {
	const uint8_t *rom;
	const uint8_t *oss;
	const uint8_t *s4;    /* $8000-$9FFF; Bounty Bob resolves each half separately. */
	const uint8_t *lower;
	const uint8_t *upper;
	const uint8_t *oss_fixed;
	const uint8_t *standard_s4;
	const uint8_t *standard_s5;
	SdxOssMode mode;
	bool sdx_128;
	bool bounty_bob;
	bool disable_on_cctl;
	bool cycle_on_cctl;
	uint8_t address_bank_mask;
	uint8_t address_bank_range;
	uint8_t address_bank_xor;
	uint8_t address_disable_mask;
	uint8_t data_bank_mask;
	uint8_t secondary_state;
	uint8_t oss_pages[16];
} SdxOss;

/* ROM contains the primary, then the secondary (with any needed padding or scratch space). */
void sdx_oss_init(SdxOss *mapper, uint8_t *rom, size_t sdx_size, uint32_t secondary_type);

/* A write clocks the data latch before applying that cycle's CCTL address. */
static inline __attribute__((always_inline)) void sdx_oss_cctl_latch_data(SdxOss *mapper, uint8_t data)
{
	if (mapper->data_bank_mask)
		mapper->secondary_state = data & mapper->data_bank_mask;
}

/* Called for an enabled Bounty Bob S4 cycle, read or write. */
static inline __attribute__((always_inline)) const uint8_t *sdx_oss_bounty_bob_s4(SdxOss *mapper, uint16_t offset)
{
	unsigned half = offset >> 12;
	unsigned address = offset & 0xfff;
	unsigned shift = half * 2;
	unsigned bank = (mapper->secondary_state >> shift) & 3;
	if (address >= 0xff6 && address <= 0xff9) {
		bank = address - 0xff6;
		mapper->secondary_state = (mapper->secondary_state & ~(3u << shift)) | (bank << shift);
	}
	return mapper->oss + OSS_PAGE_SIZE * (half * 4 + bank) + address;
}

/* Called by the SRAM-resident bus loop. Keep the decoder inlined there. */
static inline __attribute__((always_inline)) void sdx_oss_cctl(SdxOss *mapper, uint8_t address)
{
	uint8_t range = address & 0xf0;
	/* CCTL reaches both cartridges even when the secondary's ROM is hidden. */
	if (mapper->cycle_on_cctl) {
		if (++mapper->secondary_state == 5)
			mapper->secondary_state = 0;
	} else if (mapper->address_bank_mask && (!mapper->address_bank_range || range == mapper->address_bank_range)) {
		mapper->secondary_state = (address ^ mapper->address_bank_xor) &
		                          (mapper->address_bank_mask | mapper->address_disable_mask);
	}
	if (mapper->disable_on_cctl)
		mapper->secondary_state = 0x80;
	if (range == 0xe0 || (mapper->sdx_128 && range == 0xf0)) {
		mapper->s4 = NULL;
		if (!(address & 8)) {
			mapper->mode = SDX_VISIBLE;
			unsigned bank = (address ^ 7) & 7;
			if (mapper->sdx_128 && range == 0xe0)
				bank += 8;
			mapper->lower = mapper->rom + 8192 * bank;
			mapper->upper = mapper->lower + OSS_PAGE_SIZE;
			return;
		}
		mapper->mode = address & 4 ? BOTH_HIDDEN : OSS_VISIBLE;
	}

	if (mapper->mode == SDX_VISIBLE)
		return;

	if (mapper->mode == OSS_VISIBLE && !(mapper->secondary_state & 0x80)) {
		if (mapper->data_bank_mask) {
			if (mapper->standard_s5) {
				mapper->s4 = mapper->oss + 8192 * mapper->secondary_state;
				mapper->lower = mapper->standard_s5;
			} else {
				mapper->s4 = mapper->oss + 16384 * mapper->secondary_state;
				mapper->lower = mapper->s4 + 8192;
			}
			mapper->upper = mapper->lower + OSS_PAGE_SIZE;
			return;
		}
		if (mapper->standard_s5) {
			mapper->s4 = mapper->standard_s4;
			mapper->lower = mapper->standard_s5;
			mapper->upper = mapper->lower + OSS_PAGE_SIZE;
			return;
		}
		/* The banked secondaries decode the current CCTL access, including
		 * the access that hands off from SDX. */
		if (mapper->address_bank_mask || mapper->cycle_on_cctl) {
			if (!(mapper->secondary_state & mapper->address_disable_mask)) {
				mapper->lower = mapper->oss + 8192 * mapper->secondary_state;
				mapper->upper = mapper->lower + OSS_PAGE_SIZE;
				return;
			}
			mapper->lower = mapper->upper = NULL;
			return;
		}
		uint8_t page = mapper->oss_pages[address & 15];
		if (page != OSS_DISABLED) {
			mapper->lower = mapper->oss + OSS_PAGE_SIZE * page;
			mapper->upper = mapper->oss_fixed;
			return;
		}
	}
	mapper->s4 = mapper->lower = mapper->upper = NULL;
}

#endif
