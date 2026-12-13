FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );
FILE_SECBOOT ( PERMITTED );

#include <ipxe/gfx.h>

#ifdef GFX_UI
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <ipxe/console.h>
#include <ipxe/fbcon.h>
#include <ipxe/pixbuf.h>

static struct fbcon *surface;
static int owned;

int gfx_validate ( void *base, size_t aperture,
		   const struct fbcon_geometry *pixel,
		   const struct fbcon_colour_map *map ) {
	unsigned int bits = ( pixel->len * 8 );
	uint32_t red, green, blue;

	if ( ! base || pixel->width < 800 || pixel->height < 600 ||
	     pixel->width > 8192 || pixel->height > 8192 ||
	     pixel->len < 2 || pixel->len > 4 ||
	     pixel->stride < ( pixel->width * pixel->len ) ||
	     pixel->height > ( aperture / pixel->stride ) ||
	     ( pixel->height * pixel->stride ) > ( ULONG_MAX - ( ( unsigned long ) base ) ) ||
	     map->red_scale > 7 || map->green_scale > 7 || map->blue_scale > 7 ||
	     ( map->red_lsb + 8U - map->red_scale ) > bits ||
	     ( map->green_lsb + 8U - map->green_scale ) > bits ||
	     ( map->blue_lsb + 8U - map->blue_scale ) > bits )
		return -ENOTSUP;

	red = ( ( 0xffU >> map->red_scale ) << map->red_lsb );
	green = ( ( 0xffU >> map->green_scale ) << map->green_lsb );
	blue = ( ( 0xffU >> map->blue_scale ) << map->blue_lsb );
	if ( ( red & green ) || ( red & blue ) || ( green & blue ) )
		return -ENOTSUP;
	return 0;
}

void gfx_attach ( struct fbcon *fbcon ) {
	surface = fbcon;
}

void gfx_detach ( struct fbcon *fbcon ) {
	if ( surface == fbcon ) {
		surface = NULL;
		owned = 0;
	}
}

int gfx_owns ( const struct fbcon *fbcon ) {
	return ( owned && surface == fbcon );
}

int gfx_ready ( void ) {
	return ( surface != NULL );
}

int gfx_acquire ( void ) {
	owned = gfx_ready();
	return owned;
}

void gfx_release ( void ) {
	if ( owned ) {
		owned = 0;
		fbcon_resume ( surface );
	}
}

int gfx_init ( unsigned int width, unsigned int height ) {
	static const unsigned int modes[][2] = {
		{ 1920, 1080 }, { 1600, 900 }, { 1280, 720 }, { 1024, 768 },
		{ 800, 600 },
	};
	struct console_configuration config = { .graphics = 1, .exact = 1 };
	unsigned int i;
	int rc;

	gfx_idle();
	if ( width && height ) {
		config.width = width;
		config.height = height;
		if ( console_configure ( &config ) == 0 && gfx_ready() )
			return 0;
	}
	for ( i = 0 ; i < ( sizeof ( modes ) / sizeof ( modes[0] ) ) ; i++ ) {
		config.width = modes[i][0];
		config.height = modes[i][1];
		if ( console_configure ( &config ) == 0 && gfx_ready() )
			return 0;
	}
	config.exact = 0;
	rc = console_configure ( &config );
	if ( rc == 0 && gfx_ready() )
		return 0;
	console_reset();
	return ( rc ? rc : -ENOTSUP );
}

void gfx_off ( void ) {
	gfx_idle();
	gfx_assets_clear();
	if ( gfx_ready() )
		console_reset();
}

unsigned int gfx_width ( void ) {
	return surface->pixel->width;
}

unsigned int gfx_height ( void ) {
	return surface->pixel->height;
}

static uint32_t gfx_pack ( uint32_t rgb ) {
	struct fbcon_colour_map *map = surface->map;

	return ( ( ( ( rgb >> 16 ) & 255 ) >> map->red_scale ) << map->red_lsb ) |
	       ( ( ( ( rgb >> 8 ) & 255 ) >> map->green_scale ) << map->green_lsb ) |
	       ( ( ( rgb & 255 ) >> map->blue_scale ) << map->blue_lsb );
}

static unsigned int gfx_channel ( uint32_t raw, unsigned int shift,
				  unsigned int scale ) {
	unsigned int mask = ( 255 >> scale );
	return ( ( ( ( raw >> shift ) & mask ) * 255 ) / mask );
}

static uint32_t gfx_unpack ( uint32_t raw ) {
	struct fbcon_colour_map *map = surface->map;

	return ( gfx_channel ( raw, map->red_lsb, map->red_scale ) << 16 ) |
	       ( gfx_channel ( raw, map->green_lsb, map->green_scale ) << 8 ) |
	       gfx_channel ( raw, map->blue_lsb, map->blue_scale );
}

static int gfx_clip ( unsigned int x, unsigned int y, unsigned int *w,
		      unsigned int *h ) {
	if ( ! owned || x >= gfx_width() || y >= gfx_height() )
		return 0;
	if ( *w > ( gfx_width() - x ) )
		*w = ( gfx_width() - x );
	if ( *h > ( gfx_height() - y ) )
		*h = ( gfx_height() - y );
	return ( *w && *h );
}

static uint8_t * gfx_pixel ( unsigned int x, unsigned int y ) {
	return ( surface->start + ( y * surface->pixel->stride ) +
		 ( x * surface->pixel->len ) );
}

/* Supported framebuffer backends use little-endian pixel words. */
static inline void gfx_write ( uint8_t *out, uint32_t raw, size_t bytes ) {
	if ( bytes == 4 )
		memcpy ( out, &raw, 4 );
	else if ( bytes == 2 )
		memcpy ( out, &raw, 2 );
	else
		memcpy ( out, &raw, 3 );
}

void gfx_fill ( unsigned int x, unsigned int y, unsigned int w,
		unsigned int h, uint32_t rgb ) {
	unsigned int row, col;
	uint32_t raw;
	size_t bytes;
	uint8_t *out;

	if ( ! gfx_clip ( x, y, &w, &h ) )
		return;
	raw = gfx_pack ( rgb );
	bytes = surface->pixel->len;
	for ( row = 0 ; row < h ; row++ ) {
		out = gfx_pixel ( x, y + row );
		for ( col = 0 ; col < w ; col++, out += bytes )
			gfx_write ( out, raw, bytes );
	}
}

static uint32_t gfx_blend ( uint32_t fg, uint32_t bg, unsigned int a ) {
	unsigned int b = ( 255 - a );
	uint32_t result = 0;
	unsigned int shift;

	for ( shift = 0 ; shift < 24 ; shift += 8 ) {
		result |= ( ( ( ( ( fg >> shift ) & 255 ) * a ) +
			      ( ( ( bg >> shift ) & 255 ) * b ) ) / 255 ) << shift;
	}
	return result;
}

/* Average a box of premultiplied pixels when shrinking an icon. */
static uint32_t gfx_icon_sample ( const uint32_t *src, unsigned int stride,
				  unsigned int width, unsigned int height ) {
	unsigned int sums[4] = { 0 };
	unsigned int count = ( width * height );
	unsigned int row, col, channel;
	uint32_t pixel = 0, sample;

	if ( count == 1 )
		return *src;
	for ( row = 0 ; row < height ; row++ ) {
		for ( col = 0 ; col < width ; col++ ) {
			sample = src[row * stride + col];
			for ( channel = 0 ; channel < 4 ; channel++ )
				sums[channel] += ( ( sample >> ( 8 * channel ) ) & 255 );
		}
	}
	for ( channel = 0 ; channel < 4 ; channel++ )
		pixel |= ( ( sums[channel] + count / 2 ) / count ) << ( 8 * channel );
	return pixel;
}

void gfx_blit ( const struct pixel_buffer *src, unsigned int sx,
		unsigned int sy, unsigned int sw, unsigned int sh,
		unsigned int x, unsigned int y, unsigned int w,
		unsigned int h ) {
	unsigned int width = w, height = h;
	unsigned int row, col, top, bottom, left, right;
	unsigned int sample_width, sample_height, alpha;
	uint32_t pixel, bg;
	const uint32_t *in;
	uint8_t *out;
	size_t bytes;

	if ( ! src || ! sw || ! sh || sx >= src->width || sy >= src->height ||
	     sw > ( src->width - sx ) || sh > ( src->height - sy ) ||
	     ! gfx_clip ( x, y, &w, &h ) )
		return;
	bytes = surface->pixel->len;
	for ( row = 0 ; row < h ; row++ ) {
		top = ( row * sh / height );
		bottom = ( ( row + 1 ) * sh / height );
		sample_height = ( bottom > top ? bottom - top : 1 );
		in = &src->data[( sy + top ) * src->width + sx];
		out = gfx_pixel ( x, y + row );
		for ( col = 0 ; col < w ; col++, out += bytes ) {
			left = ( col * sw / width );
			pixel = in[left];
			if ( src->premultiplied ) {
				right = ( ( col + 1 ) * sw / width );
				sample_width = ( right > left ? right - left : 1 );
				pixel = gfx_icon_sample ( in + left, src->width,
							  sample_width, sample_height );
				alpha = ( pixel >> 24 );
				if ( ! alpha )
					continue;
				if ( alpha < 255 ) {
					bg = 0;
					memcpy ( &bg, out, bytes );
					pixel += gfx_blend ( 0, gfx_unpack ( bg ), alpha );
				}
			}
			gfx_write ( out, gfx_pack ( pixel ), bytes );
		}
	}
}

void gfx_alpha ( unsigned int x, unsigned int y, unsigned int w,
		 unsigned int h, unsigned int max_width, uint32_t rgb,
		 const uint8_t *mask ) {
	unsigned int pitch = ( ( w + 1 ) / 2 );
	unsigned int row, col, alpha;
	uint32_t raw, opaque;
	size_t bytes;
	uint8_t *out;

	if ( w > max_width )
		w = max_width;
	if ( ! gfx_clip ( x, y, &w, &h ) )
		return;
	opaque = gfx_pack ( rgb );
	bytes = surface->pixel->len;
	for ( row = 0 ; row < h ; row++, mask += pitch ) {
		out = gfx_pixel ( x, y + row );
		for ( col = 0 ; col < w ; col++, out += bytes ) {
			alpha = ( ( mask[col / 2] >> ( ( col & 1 ) * 4 ) ) & 15 );
			if ( ! alpha )
				continue;
			raw = opaque;
			if ( alpha < 15 ) {
				raw = 0;
				memcpy ( &raw, out, bytes );
				raw = gfx_pack ( gfx_blend ( rgb, gfx_unpack ( raw ),
							     alpha * 17 ) );
			}
			gfx_write ( out, raw, bytes );
		}
	}
}
#endif /* GFX_UI */
