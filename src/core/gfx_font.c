FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );
FILE_SECBOOT ( PERMITTED );

#include <ipxe/gfx.h>

#ifdef GFX_UI
#include <limits.h>
#include <ipxe/utf8.h>

struct gfx_glyph {
	uint32_t offset;
	uint8_t width, height;
	int8_t left, top;
	uint8_t advance;
};

struct gfx_font {
	uint8_t size, bold, ascent;
	const struct gfx_glyph *glyphs;
	const uint8_t *mask;
};

#include GFX_FONT_INC

static const struct gfx_font * gfx_font ( unsigned int size, int bold ) {
	const struct gfx_font *best = NULL;
	const struct gfx_font *font;
	unsigned int closest = UINT_MAX;
	unsigned int distance;
	unsigned int i;

	for ( i = 0 ; i < ( sizeof ( fonts ) / sizeof ( fonts[0] ) ) ; i++ ) {
		font = &fonts[i];
		if ( font->bold != bold )
			continue;
		distance = ( font->size > size ? ( font->size - size ) :
			     ( size - font->size ) );
		if ( distance < closest ) {
			closest = distance;
			best = font;
		}
	}
	return best;
}

/* Preserve the following character when a multibyte sequence is truncated. */
static unsigned int gfx_codepoint ( const char **text ) {
	struct utf8_accumulator utf8 = { 0 };
	const unsigned char *ptr = ( ( const unsigned char * ) *text );
	unsigned int character;

	while ( *ptr ) {
		if ( utf8.remaining && ! UTF8_IS_CONTINUATION ( *ptr ) ) {
			*text = ( ( const char * ) ptr );
			return UTF8_INVALID;
		}
		character = utf8_accumulate ( &utf8, *(ptr++) );
		if ( character ) {
			*text = ( ( const char * ) ptr );
			return character;
		}
	}
	*text = ( ( const char * ) ptr );
	return ( utf8.remaining ? UTF8_INVALID : 0 );
}

static const struct gfx_glyph * gfx_glyph ( const struct gfx_font *font,
					   unsigned int character ) {
	if ( character >= 0x20 && character <= 0x7e )
		return &font->glyphs[character - 0x20];
	if ( character >= 0xa0 && character <= 0xff )
		return &font->glyphs[95 + character - 0xa0];
	return &font->glyphs[95 + 96];
}

unsigned int gfx_measure ( unsigned int size, int bold, const char *text ) {
	const struct gfx_font *font = gfx_font ( size, bold );
	unsigned int character, width = 0;

	while ( ( character = gfx_codepoint ( &text ) ) != 0 ) {
		width += gfx_glyph ( font, character )->advance;
		if ( width >= 8192 )
			return 8192;
	}
	return width;
}

void gfx_text ( unsigned int x, unsigned int y, unsigned int width,
		unsigned int size, int bold, uint32_t rgb, const char *text ) {
	const struct gfx_font *font = gfx_font ( size, bold );
	const struct gfx_glyph *glyph;
	unsigned int character, advance = 0;
	int left, top;

	while ( ( character = gfx_codepoint ( &text ) ) != 0 ) {
		glyph = gfx_glyph ( font, character );
		if ( glyph->advance > ( width - advance ) )
			break;
		left = ( ( int ) ( x + advance ) ) + glyph->left;
		top = ( ( int ) ( y + font->ascent ) ) + glyph->top;
		if ( left >= 0 && top >= 0 && left < ( ( int ) ( x + width ) ) )
			gfx_alpha ( left, top, glyph->width, glyph->height,
				    x + width - left, rgb, &font->mask[glyph->offset] );
		advance += glyph->advance;
	}
}
#endif /* GFX_UI */
