#ifndef A8PICOCART_SDX_OSS_H
#define A8PICOCART_SDX_OSS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
	SDX_OSS_PROFILE_MAX = 28,  /* Two 8.3 names with CRLF. */
	SDX_ROM_SIZE = 64 * 1024,
	OSS_ROM_SIZE = 16 * 1024,
	OSS_PAGE_SIZE = 4 * 1024,
	SDX_OSS_RAM_SIZE = SDX_ROM_SIZE + OSS_ROM_SIZE + 3 * OSS_PAGE_SIZE,
	OSS_DISABLED = 0xff
};

typedef struct {
	char primary[13];
	char secondary[13];
} SdxOssProfile;

bool sdx_oss_parse_profile(const char *data, size_t size, SdxOssProfile *profile);
uint32_t sdx_oss_car_type(const uint8_t header[16]);
bool sdx_oss_checksum_ok(const uint8_t header[16], const uint8_t *rom, size_t size);

typedef enum { SDX_VISIBLE, OSS_VISIBLE, BOTH_HIDDEN } SdxOssMode;

typedef struct {
	const uint8_t *rom;
	const uint8_t *lower;
	const uint8_t *upper;
	const uint8_t *oss_fixed;
	SdxOssMode mode;
	uint8_t oss_pages[16];
} SdxOss;

/* ROM contains the primary, secondary, then three scratch pages. */
void sdx_oss_init(SdxOss *mapper, uint8_t rom[SDX_OSS_RAM_SIZE], uint32_t oss_type);

/* Called by the SRAM-resident bus loop. Keep the decoder inlined there. */
static inline __attribute__((always_inline)) void sdx_oss_cctl(SdxOss *mapper, uint8_t address)
{
	if ((address & 0xf0) == 0xe0) {
		if (!(address & 8)) {
			mapper->mode = SDX_VISIBLE;
			mapper->lower = mapper->rom + 8192 * ((address ^ 7) & 7);
			mapper->upper = mapper->lower + OSS_PAGE_SIZE;
			return;
		}
		mapper->mode = address & 4 ? BOTH_HIDDEN : OSS_VISIBLE;
	}

	if (mapper->mode == SDX_VISIBLE)
		return;

	/* CCTL reaches OSS in all modes. The enable/address bits are latched
	 * on every access, so only the current access affects the visible OSS page. */
	if (mapper->mode == OSS_VISIBLE) {
		uint8_t page = mapper->oss_pages[address & 15];
		if (page != OSS_DISABLED) {
			mapper->lower = mapper->rom + SDX_ROM_SIZE + OSS_PAGE_SIZE * page;
			mapper->upper = mapper->oss_fixed;
			return;
		}
	}
	mapper->lower = mapper->upper = NULL;
}

#endif
