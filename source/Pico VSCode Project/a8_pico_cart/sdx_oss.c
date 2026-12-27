#include "sdx_oss.h"

#include <string.h>

static bool valid_car_name(const char *name, size_t length)
{
	if (length < 5 || length > 12 || name[length - 4] != '.' ||
	    (name[length - 3] | 32) != 'c' || (name[length - 2] | 32) != 'a' ||
	    (name[length - 1] | 32) != 'r')
		return false;

	for (size_t i = 0; i < length - 4; ++i) {
		unsigned char c = name[i];
		if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
		      (c >= '0' && c <= '9') || (c && strchr("!#$%&'()-@^_`{}~", c))))
			return false;
	}
	return true;
}

bool sdx_oss_parse_profile(const char *data, size_t size, SdxOssProfile *profile)
{
	if (size > SDX_OSS_PROFILE_MAX)
		return false;

	char *names[] = { profile->primary, profile->secondary };
	size_t pos = 0;
	for (size_t line = 0; line < 2; ++line) {
		size_t start = pos;
		while (pos < size && data[pos] != '\n' && data[pos] != '\r')
			++pos;
		size_t length = pos - start;
		if (!valid_car_name(data + start, length))
			return false;
		memcpy(names[line], data + start, length);
		names[line][length] = '\0';
		if (pos < size) {
			if (data[pos] == '\r')
				++pos;
			if (pos == size || data[pos++] != '\n')
				return false;
		}
	}
	return pos == size;
}

static uint32_t read_be32(const uint8_t *data)
{
	return ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
	       ((uint32_t)data[2] << 8) | data[3];
}

uint32_t sdx_oss_car_type(const uint8_t header[16])
{
	return memcmp(header, "CART", 4) == 0 ? read_be32(header + 4) : 0;
}

bool sdx_oss_checksum_ok(const uint8_t header[16], const uint8_t *rom, size_t size)
{
	uint32_t sum = 0;
	for (size_t i = 0; i < size; ++i)
		sum += rom[i];
	return sum == read_be32(header + 8);
}

void sdx_oss_init(SdxOss *mapper, uint8_t *rom, size_t sdx_size, uint32_t oss_type)
{
	uint8_t *oss = rom + sdx_size;
	*mapper = (SdxOss) {
		.rom = rom,
		.oss = oss,
		.lower = rom,
		.upper = rom + OSS_PAGE_SIZE,
		.mode = SDX_VISIBLE,
		.sdx_128 = sdx_size == SDX_128_ROM_SIZE,
		.williams_32 = oss_type == 22
	};
	/* Atari800 MapActiveCart: type 1 maps S5 only, type 2 maps S4 and S5. */
	if (oss_type == 1) {
		mapper->standard_s5 = oss;
		return;
	}
	if (oss_type == 2) {
		mapper->standard_s4 = oss;
		mapper->standard_s5 = oss + STANDARD_8_ROM_SIZE;
		return;
	}
	if (mapper->williams_32)
		return;
	mapper->oss_fixed = oss + (oss_type == 15 ? 0 : 3 * OSS_PAGE_SIZE);
	if (oss_type == 15) {
		const uint8_t pages[] = { 1, 3, OSS_DISABLED, 2 };
		for (unsigned address = 0; address < 16; ++address)
			mapper->oss_pages[address] = pages[(address & 8) / 4 + (address & 1)];
		return;
	}

	/* Two-chip layouts differ only in the position of banks 3 and 4 in the
	 * image. Pages 4 and 5 represent simultaneous chip selects; 6 is blank. */
	uint8_t bank3 = oss_type == 3 ? 1 : 2;
	uint8_t bank4 = oss_type == 3 ? 2 : 1;
	const uint8_t pages[] = { 0, 4, 6, bank3, bank4, 5, 6, bank3 };
	memcpy(mapper->oss_pages, pages, sizeof(pages));
	memset(mapper->oss_pages + 8, OSS_DISABLED, 8);
	for (size_t i = 0; i < OSS_PAGE_SIZE; ++i) {
		uint8_t bank3_byte = oss[bank3 * OSS_PAGE_SIZE + i];
		oss[4 * OSS_PAGE_SIZE + i] = oss[i] & bank3_byte;
		oss[5 * OSS_PAGE_SIZE + i] = oss[bank4 * OSS_PAGE_SIZE + i] & bank3_byte;
	}
	memset(oss + 6 * OSS_PAGE_SIZE, 0xff, OSS_PAGE_SIZE);
}
