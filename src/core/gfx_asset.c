FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );
FILE_SECBOOT ( PERMITTED );

#include <ipxe/gfx.h>

#ifdef GFX_UI
#include <errno.h>
#include <string.h>
#include <ipxe/downloader.h>
#include <ipxe/image.h>
#include <ipxe/monojob.h>
#include <ipxe/pixbuf.h>
#include <ipxe/png.h>
#include <ipxe/timer.h>
#include <ipxe/uri.h>

#define GFX_ENCODED_LIMIT ( 512 * 1024 )
#define GFX_DECODED_LIMIT ( 3 * 1024 * 1024 )
#define GFX_SCRATCH_LIMIT ( 3 * 1024 * 1024 )
#define GFX_MENU_ICON_SIZE 128
#define GFX_MENU_ICON_ENCODED_LIMIT ( 192 * 1024 )
#define GFX_MENU_ICON_SCRATCH_LIMIT ( 160 * 1024 )
#define GFX_ICON_COUNT 32
#define GFX_ICON_NAME 64

static struct pixel_buffer *assets[GFX_ASSET_COUNT];
static char icon_names[GFX_ICON_COUNT][GFX_ICON_NAME];
static int icons;

const struct pixel_buffer * gfx_asset_image ( enum gfx_asset slot ) {
	return assets[slot];
}

int gfx_asset_icon ( const char *name ) {
	int i;

	for ( i = 0 ; i < icons ; i++ ) {
		if ( strcmp ( name, icon_names[i] ) == 0 )
			return i;
	}
	return -1;
}

void gfx_assets_clear ( void ) {
	unsigned int i;

	for ( i = 0 ; i < GFX_ASSET_COUNT ; i++ ) {
		if ( assets[i] )
			pixbuf_put ( assets[i] );
		assets[i] = NULL;
	}
	icons = 0;
}

static int gfx_asset_download ( const char *address, size_t limit,
				unsigned long duration, struct image **result ) {
	struct image *image;
	struct uri *parsed, *uri;
	int rc;

	parsed = parse_uri ( address );
	if ( ! parsed )
		return -ENOMEM;
	uri = resolve_uri ( cwuri, parsed );
	uri_put ( parsed );
	if ( ! uri )
		return -ENOMEM;
	image = alloc_image ( uri );
	uri_put ( uri );
	if ( ! image )
		return -ENOMEM;

	rc = create_downloader_bounded ( &monojob, image, limit );
	if ( rc == 0 )
		rc = monojob_wait_deadline ( NULL, duration );
	if ( rc ) {
		image_put ( image );
		return rc;
	}
	*result = image;
	return 0;
}

/** Download and decode a bounded PNG without changing global assets. */
static int gfx_load_png ( const char *address, unsigned long duration,
			  size_t encoded, unsigned int width,
			  unsigned int height, size_t decoded,
			  size_t scratch, int alpha,
			  struct pixel_buffer **pixels ) {
	struct image *image;
	int rc;

	rc = gfx_asset_download ( address, encoded, duration, &image );
	if ( rc )
		return rc;
	rc = png_pixbuf_bounded ( image, pixels, width, height, decoded,
				  scratch, alpha );
	image_put ( image );
	return rc;
}

/** Download a small, optional PNG for a structured menu item. */
int gfx_load_menu_icon ( const char *address, unsigned long duration,
			 struct pixel_buffer **pixels ) {
	return gfx_load_png ( address, duration, GFX_MENU_ICON_ENCODED_LIMIT,
			      GFX_MENU_ICON_SIZE, GFX_MENU_ICON_SIZE,
			      GFX_MENU_ICON_SIZE * GFX_MENU_ICON_SIZE *
			      sizeof ( uint32_t ), GFX_MENU_ICON_SCRATCH_LIMIT,
			      1, pixels );
}

/** Download an optional wallpaper scoped to a structured menu. */
int gfx_load_menu_background ( const char *address, unsigned long duration,
			       struct pixel_buffer **pixels ) {
	return gfx_load_png ( address, duration, GFX_ENCODED_LIMIT, 960, 540,
			      GFX_DECODED_LIMIT, GFX_SCRATCH_LIMIT, 0, pixels );
}

int gfx_asset_load ( enum gfx_asset slot, const char *address,
		     int count, char **names ) {
	static const unsigned int dimensions[][2] = {
		[GFX_LOGO] = { 512, 256 },
		[GFX_BACKGROUND] = { 960, 540 },
		[GFX_ICONS] = { 256, 256 },
	};
	struct pixel_buffer *pixels;
	size_t budget = GFX_DECODED_LIMIT;
	unsigned int i;
	int rc;

	if ( ! gfx_ready() )
		return -ENOTSUP;
	if ( slot == GFX_ICONS ) {
		if ( count <= 0 || count > GFX_ICON_COUNT )
			return -EINVAL;
		for ( i = 0 ; i < ( ( unsigned int ) count ) ; i++ ) {
			if ( strlen ( names[i] ) >= GFX_ICON_NAME )
				return -E2BIG;
		}
	} else if ( count ) {
		return -EINVAL;
	}
	for ( i = 0 ; i < GFX_ASSET_COUNT ; i++ ) {
		if ( i != slot && assets[i] )
			budget -= assets[i]->len;
	}
	rc = gfx_load_png ( address, 5 * TICKS_PER_SEC, GFX_ENCODED_LIMIT,
			    dimensions[slot][0], dimensions[slot][1], budget,
			    GFX_SCRATCH_LIMIT, ( slot == GFX_ICONS ), &pixels );
	if ( rc )
		return rc;

	if ( slot == GFX_ICONS ) {
		if ( ( pixels->width % 32 ) || ( pixels->height % 32 ) ||
		     ( ( pixels->width / 32 ) * ( pixels->height / 32 ) ) <
		     ( ( unsigned int ) count ) ) {
			pixbuf_put ( pixels );
			return -EINVAL;
		}
		for ( i = 0 ; i < ( ( unsigned int ) count ) ; i++ )
			strcpy ( icon_names[i], names[i] );
		icons = count;
	}
	if ( assets[slot] )
		pixbuf_put ( assets[slot] );
	assets[slot] = pixels;
	return 0;
}
#endif /* GFX_UI */
