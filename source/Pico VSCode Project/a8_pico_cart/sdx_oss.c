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

size_t sdx_oss_standard_rom_size(uint32_t type)
{
	switch (type) {
	case 1: return STANDARD_8_ROM_SIZE;
	case 2: return STANDARD_16_ROM_SIZE;
	case 57: return 2 * 1024;
	case 58: return 4 * 1024;
	default: return 0;
	}
}

SdxSecondaryStatus sdx_oss_check_secondary(uint32_t type, size_t sdx_size, size_t *size)
{
	switch (type) {
	case 3: case 15: case 45: *size = OSS_ROM_SIZE; break;
	case 8: case 9: case 10: case 11: case 13: case 28: case 34: case 50:
		*size = 64 * 1024;
		break;
	case 22: *size = WILLIAMS_32_ROM_SIZE; break;
	case 12: case 27: case 33: case 52: *size = 32 * 1024; break;
	case 18: *size = 40 * 1024; break;
	case 26: case 40: *size = 16 * 1024; break;
	case 39: case 44: *size = STANDARD_8_ROM_SIZE; break;
	case 46: *size = OSS_PAGE_SIZE; break;
	/* Known CAR types that cannot fit alongside either primary. */
	case 14: case 17: case 29: case 35: case 41: case 43: case 51: case 54:
		*size = 128 * 1024;
		break;
	default: *size = sdx_oss_standard_rom_size(type); break;
	}
	if (!*size)
		return SDX_SECONDARY_UNSUPPORTED;
	if (*size > SDX_OSS_RAM_SIZE - sdx_size)
		return SDX_SECONDARY_TOO_LARGE;
	return SDX_SECONDARY_OK;
}

void sdx_oss_init(SdxOss *mapper, uint8_t *rom, size_t sdx_size, uint32_t secondary_type)
{
	uint8_t *oss = rom + sdx_size;
	*mapper = (SdxOss) {
		.rom = rom,
		.oss = oss,
		.lower = rom,
		.upper = rom + OSS_PAGE_SIZE,
		.mode = SDX_VISIBLE,
		.sdx_128 = sdx_size == SDX_128_ROM_SIZE
	};
	/* Atari800 MapActiveCart: type 2 maps both cartridge windows. Other
	 * standard types end at $BFFF, with any unused S5 addresses reading FF. */
	if (secondary_type == 2) {
		mapper->standard_s4 = oss;
		mapper->standard_s5 = oss + STANDARD_8_ROM_SIZE;
		return;
	}
	size_t standard_size = sdx_oss_standard_rom_size(secondary_type);
	if (standard_size) {
		size_t padding = STANDARD_8_ROM_SIZE - standard_size;
		if (padding) {
			memmove(oss + padding, oss, standard_size);
			memset(oss, 0xff, padding);
		}
		mapper->standard_s5 = oss;
		return;
	}
	switch (secondary_type) {
	case 39: /* Atari800 access_D5: the first CCTL cycle disables Phoenix. */
		mapper->disable_on_cctl = true;
		mapper->standard_s5 = oss;
		return;
	case 40: /* Blizzard 16 KiB disables both windows on the first cycle. */
		mapper->disable_on_cctl = true;
		mapper->standard_s4 = oss;
		mapper->standard_s5 = oss + STANDARD_8_ROM_SIZE;
		return;
	case 46: /* Blizzard 4 KiB mirrors its ROM in both halves of S5. */
		memcpy(oss + OSS_PAGE_SIZE, oss, OSS_PAGE_SIZE);
		mapper->disable_on_cctl = true;
		mapper->standard_s5 = oss;
		return;
	case 26:
	case 27:
	case 28: /* Atari800 PutByte / set_bank_80BF: bit 7 disables both windows. */
		mapper->data_bank_mask = secondary_type == 26 ? 0x80 : secondary_type == 27 ? 0x81 : 0x83;
		return;
	case 18: /* Atari800 MapActiveCart: two independent 4 KiB S4 banks. */
		mapper->bounty_bob = true;
		mapper->standard_s4 = oss;
		mapper->standard_s5 = oss + 0x8000;
		return;
	case 12:
	case 13:
	case 33:
	case 34: /* Atari800 PutByte / set_bank_809F: fixed last bank in S5. */
		mapper->data_bank_mask = (secondary_type == 13 || secondary_type == 34) ? 7 : 3;
		mapper->standard_s5 = oss + 8192 * mapper->data_bank_mask;
		if (secondary_type == 33 || secondary_type == 34)
			mapper->data_bank_mask |= 0x80;
		return;
	/* Atari800 access_D5: only Williams decodes all CCTL addresses. */
	case 8:
	case 22:
		mapper->address_bank_mask = secondary_type == 22 ? 3 : 7;
		mapper->address_disable_mask = 8;
		return;
	case 9:
	case 10:
	case 11:
		mapper->address_bank_range = secondary_type == 9 ? 0x70 : secondary_type == 10 ? 0xd0 : 0xe0;
		mapper->address_bank_mask = mapper->address_bank_xor = 7;
		mapper->address_disable_mask = 8;
		return;
	case 50: /* Atari800 access_D5: A4 disables, A3 is ignored. */
		mapper->address_bank_mask = 7;
		mapper->address_disable_mask = 0x10;
		return;
	case 52: /* Atari800 access_D5: banks 0 through 3, then off. */
		mapper->cycle_on_cctl = true;
		mapper->address_disable_mask = 4;
		return;
	default:
		break;
	}
	if (secondary_type == 15 || secondary_type == 44) {
		/* Atari800 access_D5: OSS 8 KiB shares the M091 address decode
		 * but has different banks under A0 and A3. */
		const uint8_t m091_pages[] = { 1, 3, OSS_DISABLED, 2 };
		const uint8_t oss8_pages[] = { 1, 1, OSS_DISABLED, 0 };
		const uint8_t *pages = secondary_type == 15 ? m091_pages : oss8_pages;
		mapper->oss_fixed = oss;
		for (unsigned address = 0; address < 16; ++address)
			mapper->oss_pages[address] = pages[(address & 8) / 4 + (address & 1)];
		return;
	}
	mapper->oss_fixed = oss + 3 * OSS_PAGE_SIZE;

	/* Two-chip layouts differ only in the position of banks 3 and 4 in the
	 * image. Pages 4 and 5 represent simultaneous chip selects; 6 is blank. */
	uint8_t bank3 = secondary_type == 3 ? 1 : 2;
	uint8_t bank4 = secondary_type == 3 ? 2 : 1;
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
