/* Link with sdx_oss.c and add the firmware directory to the include path. */
#include <assert.h>
#include "sdx_oss.h"

static uint8_t rom[160 * 1024];

static void check_secondary_sizes(void)
{
	static const struct { uint32_t type; size_t kib; } images[] = {
		{ 1, 8 }, { 2, 16 }, { 3, 16 }, { 8, 64 }, { 9, 64 }, { 10, 64 },
		{ 11, 64 }, { 12, 32 }, { 13, 64 }, { 14, 128 }, { 15, 16 },
		{ 17, 128 }, { 18, 40 }, { 22, 32 }, { 26, 16 }, { 27, 32 }, { 28, 64 },
		{ 29, 128 }, { 33, 32 }, { 34, 64 }, { 35, 128 }, { 39, 8 }, { 40, 16 },
		{ 41, 128 }, { 43, 128 }, { 44, 8 }, { 45, 16 }, { 46, 4 }, { 50, 64 },
		{ 51, 128 }, { 52, 32 }, { 54, 128 }, { 57, 2 }, { 58, 4 }
	};
	for (size_t i = 0; i < sizeof(images) / sizeof(images[0]); ++i) {
		size_t size;
		assert(sdx_oss_check_secondary(images[i].type, 65536, &size) ==
		       (images[i].kib < 128 ? SDX_SECONDARY_OK : SDX_SECONDARY_TOO_LARGE));
		assert(size == images[i].kib * 1024);
		assert(sdx_oss_check_secondary(images[i].type, 131072, &size) ==
		       (images[i].kib <= 32 ? SDX_SECONDARY_OK : SDX_SECONDARY_TOO_LARGE));
		assert(size == images[i].kib * 1024);
	}
}

static void check_williams_64(void)
{
	size_t size;
	assert(sdx_oss_check_secondary(8, 65536, &size) == SDX_SECONDARY_OK);
	assert(size == 65536);
	assert(sdx_oss_check_secondary(8, 131072, &size) == SDX_SECONDARY_TOO_LARGE);
	assert(sdx_oss_check_secondary(14, 65536, &size) == SDX_SECONDARY_TOO_LARGE);
	assert(sdx_oss_check_secondary(264, 65536, &size) == SDX_SECONDARY_UNSUPPORTED);

	SdxOss mapper;
	uint8_t *secondary = rom + 65536;
	sdx_oss_init(&mapper, rom, 65536, 8);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(!mapper.s4 && !mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0x76);
	assert(!mapper.s4 && mapper.lower == secondary + 0xc000);
	assert(mapper.upper == secondary + 0xd000);
	sdx_oss_cctl(&mapper, 0x7f);
	assert(!mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0x77);
	assert(mapper.lower == secondary + 0xe000);
}

static void check_inverted_address_banks(uint32_t type, uint8_t base)
{
	SdxOss mapper;
	const uint8_t *secondary = rom + 65536;
	sdx_oss_init(&mapper, rom, 65536, type);
	sdx_oss_cctl(&mapper, base + 1); /* Latch bank 6 under SDX. */
	assert(mapper.lower == rom);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(!mapper.s4 && mapper.lower == secondary + 0xc000);
	assert(mapper.upper == secondary + 0xd000);
	sdx_oss_cctl(&mapper, 0x01); /* Outside its register range. */
	assert(mapper.lower == secondary + 0xc000);
	sdx_oss_cctl(&mapper, base + 8);
	assert(!mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xec);
	sdx_oss_cctl(&mapper, base + 7); /* Latch bank 0 with both hidden. */
	assert(!mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.lower == secondary && mapper.upper == secondary + 0x1000);
}

static void check_stacked_sdx(void)
{
	size_t size;
	assert(sdx_oss_check_secondary(11, 65536, &size) == SDX_SECONDARY_OK);
	assert(size == 65536);
	assert(sdx_oss_check_secondary(11, 131072, &size) == SDX_SECONDARY_TOO_LARGE);
	SdxOss mapper;
	sdx_oss_init(&mapper, rom, 65536, 11);
	sdx_oss_cctl(&mapper, 0xe1);
	assert(mapper.lower == rom + 0xc000);
	/* Both CARs see $D5E9, so this disables both ROMs. */
	sdx_oss_cctl(&mapper, 0xe9);
	assert(mapper.mode == OSS_VISIBLE && !mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xd6);
	assert(!mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xe7);
	assert(mapper.mode == SDX_VISIBLE && mapper.lower == rom);
}

static void check_xegs(size_t sdx_size, uint32_t type, size_t last_bank)
{
	SdxOss mapper;
	const uint8_t *secondary = rom + sdx_size;
	sdx_oss_init(&mapper, rom, sdx_size, type);
	sdx_oss_cctl_latch_data(&mapper, 0xfe);
	sdx_oss_cctl(&mapper, 0x35);
	assert(!mapper.s4 && mapper.lower == rom);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.s4 == secondary + last_bank - 0x2000);
	assert(mapper.lower == secondary + last_bank && mapper.upper == mapper.lower + 0x1000);
	sdx_oss_cctl(&mapper, 0x01); /* A read does not clock the data latch. */
	assert(mapper.s4 == secondary + last_bank - 0x2000);
	sdx_oss_cctl(&mapper, 0xec);
	sdx_oss_cctl_latch_data(&mapper, 0xff);
	sdx_oss_cctl(&mapper, 0x02);
	assert(!mapper.s4 && !mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.s4 == secondary + last_bank && mapper.lower == mapper.s4);
}

static void check_bounty_bob(void)
{
	SdxOss mapper;
	const uint8_t *secondary = rom + 65536;
	sdx_oss_init(&mapper, rom, 65536, 18);
	assert(!mapper.s4);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.lower == secondary + 0x8000 && mapper.upper == secondary + 0x9000);
	assert(sdx_oss_bounty_bob_s4(&mapper, 0x123) == secondary + 0x123);
	assert(sdx_oss_bounty_bob_s4(&mapper, 0x1123) == secondary + 0x4123);
	assert(sdx_oss_bounty_bob_s4(&mapper, 0x0ff9) == secondary + 0x3ff9);
	assert(sdx_oss_bounty_bob_s4(&mapper, 0x1ff7) == secondary + 0x5ff7);
	assert(sdx_oss_bounty_bob_s4(&mapper, 0x0ffa) == secondary + 0x3ffa);
	assert(sdx_oss_bounty_bob_s4(&mapper, 0x00f6) == secondary + 0x30f6);
	sdx_oss_cctl(&mapper, 0xe7);
	assert(!mapper.s4 && mapper.lower == rom);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(sdx_oss_bounty_bob_s4(&mapper, 0x123) == secondary + 0x3123);
	assert(sdx_oss_bounty_bob_s4(&mapper, 0x1123) == secondary + 0x5123);
}

static void check_megacart(size_t sdx_size, uint32_t type, size_t last_bank)
{
	SdxOss mapper;
	const uint8_t *secondary = rom + sdx_size;
	sdx_oss_init(&mapper, rom, sdx_size, type);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.s4 == secondary && mapper.lower == secondary + 0x2000);
	sdx_oss_cctl_latch_data(&mapper, 0xff);
	sdx_oss_cctl(&mapper, 0x00);
	assert(!mapper.s4 && !mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0x02); /* Reads cannot reenable the ROM. */
	assert(!mapper.s4 && !mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xec);
	sdx_oss_cctl_latch_data(&mapper, 0x7f);
	sdx_oss_cctl(&mapper, 0x03);
	assert(!mapper.s4 && !mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.s4 == secondary + last_bank);
	assert(mapper.lower == secondary + last_bank + 0x2000);
	assert(mapper.upper == secondary + last_bank + 0x3000);
	sdx_oss_cctl_latch_data(&mapper, 0x00);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.s4 == secondary && mapper.lower == secondary + 0x2000);
}

static void check_switchable_xegs(size_t sdx_size, uint32_t type, size_t last_bank)
{
	SdxOss mapper;
	const uint8_t *secondary = rom + sdx_size;
	sdx_oss_init(&mapper, rom, sdx_size, type);
	sdx_oss_cctl_latch_data(&mapper, 0xff);
	sdx_oss_cctl(&mapper, 0x22);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(!mapper.s4 && !mapper.lower && !mapper.upper);
	sdx_oss_cctl_latch_data(&mapper, 0x7e);
	sdx_oss_cctl(&mapper, 0x04);
	assert(mapper.s4 == secondary + last_bank - 0x2000);
	assert(mapper.lower == secondary + last_bank && mapper.upper == mapper.lower + 0x1000);
	sdx_oss_cctl(&mapper, 0xdf); /* No data latch on a read. */
	assert(mapper.s4 == secondary + last_bank - 0x2000);
	sdx_oss_cctl_latch_data(&mapper, 0x80);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(!mapper.s4 && !mapper.lower && !mapper.upper);
}

static void check_one_shot(size_t sdx_size, uint32_t type, size_t expected_size)
{
	size_t size;
	assert(sdx_oss_check_secondary(type, sdx_size, &size) == SDX_SECONDARY_OK);
	assert(size == expected_size);
	SdxOss mapper;
	sdx_oss_init(&mapper, rom, sdx_size, type);
	/* The handoff is itself a D5 access: the secondary never drives ROM. */
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.mode == OSS_VISIBLE && !mapper.s4 && !mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0x00);
	assert(!mapper.s4 && !mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xe7);
	sdx_oss_cctl(&mapper, 0xe9);
	assert(!mapper.s4 && !mapper.lower && !mapper.upper);
}

static void check_oss_8k(size_t sdx_size)
{
	SdxOss mapper;
	uint8_t *secondary = rom + sdx_size;
	secondary[0x4000] = 0x5a;
	sdx_oss_init(&mapper, rom, sdx_size, 44);
	assert(secondary[0x4000] == 0x5a);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(!mapper.s4 && !mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xe9);
	assert(!mapper.s4 && mapper.lower == secondary && mapper.upper == secondary);
	sdx_oss_cctl(&mapper, 0x81);
	assert(mapper.lower == secondary + 0x1000 && mapper.upper == secondary);
	sdx_oss_cctl(&mapper, 0x88);
	assert(!mapper.lower && !mapper.upper);
}

static void check_turbosoft_64(void)
{
	SdxOss mapper;
	const uint8_t *secondary = rom + 65536;
	sdx_oss_init(&mapper, rom, 65536, 50);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(!mapper.s4 && mapper.lower == secondary && mapper.upper == secondary + 0x1000);
	sdx_oss_cctl(&mapper, 0x0f); /* A3 ignored, A4 clear. */
	assert(mapper.lower == secondary + 0xe000 && mapper.upper == secondary + 0xf000);
	sdx_oss_cctl(&mapper, 0x17);
	assert(!mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xa4);
	assert(mapper.lower == secondary + 0x8000);
}

static void check_ultracart(size_t sdx_size)
{
	SdxOss mapper;
	const uint8_t *secondary = rom + sdx_size;
	sdx_oss_init(&mapper, rom, sdx_size, 52);
	sdx_oss_cctl(&mapper, 0x99); /* Bank 1 while SDX remains visible. */
	assert(mapper.lower == rom);
	sdx_oss_cctl(&mapper, 0xe8); /* The handoff is another clock. */
	assert(!mapper.s4 && mapper.lower == secondary + 0x4000);
	assert(mapper.upper == secondary + 0x5000);
	sdx_oss_cctl_latch_data(&mapper, 0xff);
	sdx_oss_cctl(&mapper, 0x99); /* A write is also one clock. */
	assert(mapper.lower == secondary + 0x6000);
	sdx_oss_cctl(&mapper, 0x99);
	assert(!mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0x99);
	assert(mapper.lower == secondary && mapper.upper == secondary + 0x1000);
	sdx_oss_cctl(&mapper, 0xe7);
	sdx_oss_cctl(&mapper, 0xec);
	sdx_oss_cctl(&mapper, 0x11);
	assert(!mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.mode == OSS_VISIBLE && !mapper.lower && !mapper.upper);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.lower == secondary);
}

static void check_banks(size_t sdx_size)
{
	SdxOss mapper;
	sdx_oss_init(&mapper, rom, sdx_size, 3);
	assert(mapper.lower == rom);

	sdx_oss_cctl(&mapper, 0xe0);
	assert(mapper.lower == rom + (sdx_size == 131072 ? 15 : 7) * 8192);
	assert(mapper.upper == mapper.lower + 4096);
	sdx_oss_cctl(&mapper, 0xf7);
	assert(mapper.lower == rom + (sdx_size == 131072 ? 0 : 7) * 8192);

	/* Both register ranges can hand off on type 43; only Ex on type 11. */
	sdx_oss_cctl(&mapper, sdx_size == 131072 ? 0xf8 : 0xe8);
	assert(mapper.mode == OSS_VISIBLE && mapper.lower == NULL);
	sdx_oss_cctl(&mapper, 0x03);
	assert(mapper.s4 == NULL);
	assert(mapper.lower == rom + sdx_size + 4096);
	assert(mapper.upper == rom + sdx_size + 3 * 4096);
	sdx_oss_cctl(&mapper, sdx_size == 131072 ? 0xfc : 0xec);
	sdx_oss_cctl(&mapper, 0x00);
	assert(mapper.mode == BOTH_HIDDEN && mapper.lower == NULL && mapper.upper == NULL);
	sdx_oss_cctl(&mapper, 0xe7);
	assert(mapper.mode == SDX_VISIBLE);
	assert(mapper.lower == rom + (sdx_size == 131072 ? 65536 : 0));
}

static void check_oss_type_15_handoff(void)
{
	SdxOss mapper;
	sdx_oss_init(&mapper, rom, 131072, 15);

	/* Odd handoff accesses select an OSS page on the same cycle. */
	sdx_oss_cctl(&mapper, 0xe9);
	assert(mapper.mode == OSS_VISIBLE);
	assert(mapper.s4 == NULL);
	assert(mapper.lower == rom + 131072 + 2 * 4096);
	assert(mapper.upper == rom + 131072);
	sdx_oss_cctl(&mapper, 0xec);
	assert(mapper.mode == BOTH_HIDDEN && mapper.lower == NULL);
	sdx_oss_cctl(&mapper, 0xf7);
	sdx_oss_cctl(&mapper, 0xf9);
	assert(mapper.mode == OSS_VISIBLE);
	assert(mapper.lower == rom + 131072 + 2 * 4096);
}

static void check_williams_32(size_t sdx_size)
{
	SdxOss mapper;
	sdx_oss_init(&mapper, rom, sdx_size, 22);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.lower == NULL && mapper.upper == NULL);
	for (unsigned bank = 0; bank < 4; ++bank) {
		sdx_oss_cctl(&mapper, 0x74 + bank);
		assert(mapper.s4 == NULL);
		assert(mapper.lower == rom + sdx_size + 8192 * bank);
		assert(mapper.upper == mapper.lower + 4096);
	}
	sdx_oss_cctl(&mapper, 0x0b);
	assert(mapper.lower == NULL && mapper.upper == NULL);
	sdx_oss_cctl(&mapper, 0x02);
	assert(mapper.lower == rom + sdx_size + 16384);
	sdx_oss_cctl(&mapper, 0xec);
	sdx_oss_cctl(&mapper, 0x00);
	assert(mapper.lower == NULL && mapper.upper == NULL);
	sdx_oss_cctl(&mapper, 0xe7);
	assert(mapper.lower == rom + (sdx_size == 131072 ? 65536 : 0));
}

static void check_standard_8k(size_t sdx_size)
{
	assert(sdx_oss_standard_rom_size(1) == 8192);
	uint8_t *secondary = rom + sdx_size;
	secondary[0x0000] = 0x11;
	secondary[0x0fff] = 0x22;
	secondary[0x1000] = 0x33;
	secondary[0x1fff] = 0x44;
	secondary[0x4000] = 0xa5;
	SdxOss mapper;
	sdx_oss_init(&mapper, rom, sdx_size, 1);
	assert(mapper.s4 == NULL);
	assert(mapper.lower == rom && mapper.upper == rom + 0x1000);
	assert(secondary[0x4000] == 0xa5);  /* No OSS scratch writes. */

	sdx_oss_cctl(&mapper, sdx_size == 131072 ? 0xf8 : 0xe8);
	assert(mapper.mode == OSS_VISIBLE);
	assert(mapper.s4 == NULL);
	assert(mapper.lower == secondary && mapper.upper == secondary + 0x1000);
	assert(mapper.lower[0] == 0x11 && mapper.lower[0xfff] == 0x22);
	assert(mapper.upper[0] == 0x33 && mapper.upper[0xfff] == 0x44);
	for (unsigned address = 0; address < 16; ++address) {
		sdx_oss_cctl(&mapper, 0xd0 + address);
		assert(mapper.lower == secondary && mapper.upper == secondary + 0x1000);
	}
	sdx_oss_cctl(&mapper, 0xec);
	sdx_oss_cctl(&mapper, 0x00);
	assert(mapper.mode == BOTH_HIDDEN && mapper.lower == NULL && mapper.upper == NULL);
	sdx_oss_cctl(&mapper, 0xe7);
	assert(mapper.mode == SDX_VISIBLE);
	assert(mapper.lower == rom + (sdx_size == 131072 ? 65536 : 0));
}

static void check_standard_16k(size_t sdx_size)
{
	assert(sdx_oss_standard_rom_size(2) == 16384);
	uint8_t *secondary = rom + sdx_size;
	secondary[0x0000] = 0x10;
	secondary[0x1fff] = 0x20;
	secondary[0x2000] = 0x30;
	secondary[0x2fff] = 0x40;
	secondary[0x3000] = 0x50;
	secondary[0x3fff] = 0x60;
	SdxOss mapper;
	sdx_oss_init(&mapper, rom, sdx_size, 2);
	assert(mapper.s4 == NULL);

	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.s4 == secondary);
	assert(mapper.s4[0] == 0x10 && mapper.s4[0x1fff] == 0x20);
	assert(mapper.lower == secondary + 0x2000 && mapper.upper == secondary + 0x3000);
	assert(mapper.lower[0] == 0x30 && mapper.lower[0xfff] == 0x40);
	assert(mapper.upper[0] == 0x50 && mapper.upper[0xfff] == 0x60);
	sdx_oss_cctl(&mapper, 0xdd);
	assert(mapper.s4 == secondary);
	assert(mapper.lower == secondary + 0x2000 && mapper.upper == secondary + 0x3000);
	sdx_oss_cctl(&mapper, 0xe4);
	assert(mapper.s4 == NULL);
	assert(mapper.mode == SDX_VISIBLE && mapper.lower == rom + (sdx_size == 131072 ? 0x16000 : 0x6000));
	sdx_oss_cctl(&mapper, 0xeb);
	assert(mapper.s4 == secondary);
	sdx_oss_cctl(&mapper, 0xef);
	assert(mapper.s4 == NULL);
	assert(mapper.mode == BOTH_HIDDEN && mapper.lower == NULL && mapper.upper == NULL);
}

static void check_padded_standard(size_t sdx_size, uint32_t type, size_t payload_offset)
{
	uint8_t *secondary = rom + sdx_size;
	size_t payload_size = 0x2000 - payload_offset;
	assert(sdx_oss_standard_rom_size(type) == payload_size);
	secondary[-1] = 0x5a;
	secondary[0x2000] = 0xa5;
	for (size_t i = 0; i < 0x2000; ++i)
		secondary[i] = i < payload_size ? (uint8_t)(i * 7 + 3) : 0x42;
	SdxOss mapper;
	sdx_oss_init(&mapper, rom, sdx_size, type);

	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.s4 == NULL);
	assert(mapper.lower == secondary && mapper.upper == secondary + 0x1000);
	assert(secondary[-1] == 0x5a && secondary[0x2000] == 0xa5);
	for (size_t i = 0; i < 0x2000; ++i) {
		uint8_t actual = i < 0x1000 ? mapper.lower[i] : mapper.upper[i - 0x1000];
		uint8_t expected = i < payload_offset ? 0xff : (uint8_t)((i - payload_offset) * 7 + 3);
		assert(actual == expected);
	}
	sdx_oss_cctl(&mapper, 0xd8);
	assert(mapper.s4 == NULL);
	assert(mapper.lower == secondary && mapper.upper == secondary + 0x1000);
	sdx_oss_cctl(&mapper, 0xec);
	assert(mapper.s4 == NULL && mapper.lower == NULL && mapper.upper == NULL);
	sdx_oss_cctl(&mapper, 0xe8);
	assert(mapper.lower == secondary && mapper.upper == secondary + 0x1000);
}

int main(void)
{
	check_secondary_sizes();
	check_williams_64();
	check_inverted_address_banks(9, 0x70);
	check_inverted_address_banks(10, 0xd0);
	check_stacked_sdx();
	check_xegs(65536, 12, 0x6000);
	check_xegs(131072, 12, 0x6000);
	check_xegs(65536, 13, 0xe000);
	check_bounty_bob();
	check_megacart(65536, 26, 0);
	check_megacart(131072, 26, 0);
	check_megacart(65536, 27, 0x4000);
	check_megacart(131072, 27, 0x4000);
	check_megacart(65536, 28, 0xc000);
	check_switchable_xegs(65536, 33, 0x6000);
	check_switchable_xegs(131072, 33, 0x6000);
	check_switchable_xegs(65536, 34, 0xe000);
	check_one_shot(65536, 39, 8192);
	check_one_shot(131072, 39, 8192);
	check_one_shot(65536, 40, 16384);
	check_one_shot(131072, 40, 16384);
	check_oss_8k(65536);
	check_oss_8k(131072);
	check_one_shot(65536, 46, 4096);
	check_one_shot(131072, 46, 4096);
	check_turbosoft_64();
	check_ultracart(65536);
	check_ultracart(131072);
	assert(sdx_oss_standard_rom_size(257) == 0);
	check_banks(65536);
	check_banks(131072);
	check_oss_type_15_handoff();
	check_williams_32(65536);
	check_williams_32(131072);
	check_standard_8k(65536);
	check_standard_8k(131072);
	check_standard_16k(65536);
	check_standard_16k(131072);
	/* Atari800 maps type 57 ROM at $B800-$BFFF, above $1800 bytes of FF. */
	check_padded_standard(65536, 57, 0x1800);
	check_padded_standard(131072, 57, 0x1800);
	/* Type 58 ROM starts at $B000, not mirrored into $A000. */
	check_padded_standard(65536, 58, 0x1000);
	check_padded_standard(131072, 58, 0x1000);
}
