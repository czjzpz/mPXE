FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );

#include <ipxe/gfx.h>

#if defined ( GFX_UI ) && defined ( PLATFORM_linux )
#include <string.h>
#include <ipxe/fbcon.h>
#include <ipxe/pixbuf.h>
#include <ipxe/test.h>
#include <ipxe/xferbuf.h>

#define TEST_STRIDE ( 800 * 4 + 16 )

static uint8_t pixels[TEST_STRIDE * 600];

static void gfx_test_exec ( void ) {
	struct fbcon_geometry geometry = { 800, 600, 4, TEST_STRIDE };
	struct fbcon_colour_map map = { 0, 0, 0, 16, 8, 0 };
	struct fbcon fbcon = { .start = pixels, .pixel = &geometry, .map = &map };
	uint32_t icon_data[] = { 0, 0xffff0000, 0, 0 };
	struct pixel_buffer icon = {
		.width = 4,
		.height = 1,
		.data = icon_data,
		.premultiplied = 1,
	};
	struct xfer_buffer download = { .limit = 8 };
	const size_t last = ( 599 * TEST_STRIDE + 799 * 4 );
	const uint8_t mask = 0x80;

	ok ( gfx_validate ( pixels, sizeof ( pixels ), &geometry, &map ) == 0 );
	ok ( gfx_validate ( pixels, sizeof ( pixels ) - 1, &geometry, &map ) != 0 );
	memset ( pixels, 0x5a, sizeof ( pixels ) );
	gfx_attach ( &fbcon );
	ok ( gfx_acquire() );
	gfx_fill ( 799, 599, 50, 50, 0x123456 );
	ok ( pixels[last - 1] == 0x5a );
	ok ( pixels[last] == 0x56 && pixels[last + 1] == 0x34 &&
	     pixels[last + 2] == 0x12 && pixels[last + 3] == 0 );
	ok ( pixels[last + 4] == 0x5a );

	map.red_lsb = 0;
	map.blue_lsb = 16;
	gfx_fill ( 0, 0, 1, 1, 0x123456 );
	ok ( pixels[0] == 0x12 && pixels[1] == 0x34 && pixels[2] == 0x56 );
	gfx_fill ( 0, 0, 2, 1, 0 );
	gfx_alpha ( 0, 0, 2, 1, 2, 0xffffff, &mask );
	ok ( pixels[0] == 0 && pixels[4] == 136 && pixels[5] == 136 &&
	     pixels[6] == 136 );

	/* Shrinking averages the opaque pixel with its transparent neighbour. */
	gfx_fill ( 0, 0, 2, 1, 0x0000ff );
	gfx_blit ( &icon, 0, 0, 4, 1, 0, 0, 2, 1 );
	ok ( pixels[0] == 128 && pixels[1] == 0 && pixels[2] == 127 );
	ok ( pixels[4] == 0 && pixels[5] == 0 && pixels[6] == 255 );

	geometry.len = 2;
	map = ( struct fbcon_colour_map ) { 3, 2, 3, 11, 5, 0 };
	ok ( gfx_validate ( pixels, sizeof ( pixels ), &geometry, &map ) == 0 );
	gfx_fill ( 0, 0, 2, 1, 0xff0000 );
	ok ( pixels[0] == 0 && pixels[1] == 0xf8 && pixels[2] == 0 &&
	     pixels[3] == 0xf8 );
	gfx_detach ( &fbcon );
	ok ( ! gfx_ready() );
	ok ( gfx_measure ( 20, 0, "WW" ) > gfx_measure ( 20, 0, "ii" ) );
	ok ( gfx_measure ( 20, 0, "é" ) > 0 );
	ok ( gfx_measure ( 20, 0, "\xc3" "A" ) == gfx_measure ( 20, 0, "�A" ) );
	ok ( gfx_measure ( 20, 0, "\xc3" ) == gfx_measure ( 20, 0, "�" ) );

	xferbuf_malloc_init ( &download );
	ok ( xferbuf_write ( &download, 8, "", 0 ) == 0 );
	ok ( xferbuf_write ( &download, 9, "", 0 ) != 0 );
	ok ( xferbuf_write ( &download, 8, "x", 1 ) != 0 );
	ok ( download.len == 8 && download.max == 8 );
	xferbuf_free ( &download );
}

struct self_test gfx_test __self_test = {
	.name = "gfx",
	.exec = gfx_test_exec,
};
#endif
