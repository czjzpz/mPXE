FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );
FILE_SECBOOT ( PERMITTED );

#include <ipxe/gfx.h>

#ifdef GFX_UI
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ipxe/dynui.h>
#include <ipxe/image.h>
#include <ipxe/pixbuf.h>
#include <ipxe/timer.h>
#include <usr/imgmgmt.h>

#define MPXE_MENU_LIMIT ( 64 * 1024 )
#define MPXE_ITEM_LIMIT 32

struct mpxe_parser {
	char *next;
};

struct mpxe_item {
	const char *label;
	const char *description;
	const char *icon;
	const char *boot;
};

struct mpxe_menu {
	const char *title;
	const char *background;
	int willow;
	unsigned int count;
	struct mpxe_item items[MPXE_ITEM_LIMIT];
};

static const struct gfx_theme mpxe_test_theme = {
	.background = 0x151b27, .surface = 0x202a3b, .selection = 0x324564,
	.accent = 0xb4dbf2, .text = 0xedf4f8, .secondary = 0xb4c2d1,
	.muted = 0x708696, .success = 0x92c9ac, .warning = 0xe6b873,
	.error = 0xd87575,
};

static char * mpxe_skip ( struct mpxe_parser *parser ) {
	char *next = parser->next;

	while ( 1 ) {
		while ( isspace ( ( unsigned char ) *next ) )
			next++;
		if ( *next != '#' )
			break;
		while ( *next && *next != '\n' )
			next++;
	}
	return ( parser->next = next );
}

static int mpxe_keyword ( struct mpxe_parser *parser, const char *word ) {
	char *next = mpxe_skip ( parser );
	size_t len = strlen ( word );

	if ( strncmp ( next, word, len ) != 0 ||
	     ( next[len] != '{' && next[len] != '"' &&
	       ! isspace ( ( unsigned char ) next[len] ) ) )
		return 0;
	parser->next += len;
	return 1;
}

static int mpxe_brace ( struct mpxe_parser *parser, char brace ) {
	if ( *mpxe_skip ( parser ) != brace )
		return 0;
	parser->next++;
	return 1;
}

/** Parse a nonempty quoted string in place. */
static const char * mpxe_string ( struct mpxe_parser *parser ) {
	char *src = mpxe_skip ( parser );
	char *value;
	char *out;

	if ( *src != '"' )
		return NULL;
	value = out = ++src;
	while ( *src != '"' ) {
		if ( *src == '\\' ) {
			src++;
			if ( *src != '\\' && *src != '"' )
				return NULL;
		}
		if ( ( unsigned char ) *src < ' ' || *src == 0x7f )
			return NULL;
		*(out++) = *(src++);
	}
	parser->next = ( src + 1 );
	*out = '\0';
	return ( out != value ? value : NULL );
}

static int mpxe_parse_item ( struct mpxe_parser *parser,
			     struct mpxe_item *item ) {
	const char **field;

	item->label = mpxe_string ( parser );
	if ( ! item->label || ! mpxe_brace ( parser, '{' ) )
		return -EINVAL;
	while ( ! mpxe_brace ( parser, '}' ) ) {
		if ( mpxe_keyword ( parser, "description" ) )
			field = &item->description;
		else if ( mpxe_keyword ( parser, "icon" ) )
			field = &item->icon;
		else if ( mpxe_keyword ( parser, "boot" ) )
			field = &item->boot;
		else
			return -EINVAL;

		if ( *field || ! ( *field = mpxe_string ( parser ) ) )
			return -EINVAL;
	}
	return ( item->boot ? 0 : -EINVAL );
}

static int mpxe_parse ( struct mpxe_parser *parser, struct mpxe_menu *menu ) {
	const char *theme;
	int rc;

	if ( mpxe_keyword ( parser, "theme" ) ) {
		theme = mpxe_string ( parser );
		if ( ! theme )
			return -EINVAL;
		if ( strcmp ( theme, "willow" ) == 0 )
			menu->willow = 1;
		else if ( strcmp ( theme, "test" ) != 0 )
			return -EINVAL;
	}
	if ( ! mpxe_keyword ( parser, "menu" ) || ! mpxe_brace ( parser, '{' ) )
		return -EINVAL;
	while ( ! mpxe_brace ( parser, '}' ) ) {
		if ( mpxe_keyword ( parser, "title" ) ) {
			if ( menu->title || ! ( menu->title = mpxe_string ( parser ) ) )
				return -EINVAL;
		} else if ( mpxe_keyword ( parser, "background" ) ) {
			if ( menu->background ||
			     ! ( menu->background = mpxe_string ( parser ) ) )
				return -EINVAL;
		} else if ( mpxe_keyword ( parser, "item" ) ) {
			if ( menu->count == MPXE_ITEM_LIMIT )
				return -E2BIG;
			rc = mpxe_parse_item ( parser, &menu->items[menu->count] );
			if ( rc )
				return rc;
			menu->count++;
		} else {
			return -EINVAL;
		}
	}
	return ( menu->title && menu->count && ! *mpxe_skip ( parser ) ?
		 0 : -EINVAL );
}

static void mpxe_load_assets ( const struct mpxe_menu *menu,
			      struct gfx_menu_item *items,
			      struct pixel_buffer **background ) {
	const unsigned long duration = ( 5 * TICKS_PER_SEC );
	unsigned long start = currticks();
	unsigned long elapsed;
	unsigned int i;

	if ( menu->background )
		gfx_load_menu_background ( menu->background, duration, background );
	for ( i = 0 ; i < menu->count ; i++ ) {
		if ( ! menu->items[i].icon )
			continue;
		elapsed = ( currticks() - start );
		if ( elapsed >= duration )
			break;
		gfx_load_menu_icon ( menu->items[i].icon, duration - elapsed,
				     &items[i].icon );
	}
}

static int mpxe_boot ( const char *uri ) {
	struct image *target;
	int rc;

	rc = imgdownload_string ( uri, 0, 0, &target );
	if ( rc )
		return rc;
	target->flags |= IMAGE_AUTO_UNREGISTER;
	return image_exec ( target );
}

static int mpxe_run ( const struct mpxe_menu *menu ) {
	struct gfx_menu_item items[MPXE_ITEM_LIMIT] = { { 0 } };
	struct pixel_buffer *background = NULL;
	const struct gfx_boot_presentation *previous;
	struct gfx_boot_presentation boot;
	struct gfx_theme saved_theme;
	struct dynamic_ui *ui;
	struct dynamic_item *selected = NULL;
	const char *select = NULL;
	const char *boot_uri = NULL;
	char name[12];
	unsigned int i;
	int rc;

	ui = alloc_dynui ( NULL, menu->title );
	if ( ! ui )
		return -ENOMEM;
	ui->gfx_items = items;
	ui->gfx_grid = menu->willow;
	for ( i = 0 ; i < menu->count ; i++ ) {
		snprintf ( name, sizeof ( name ), "%d", ( ( int ) i ) );
		if ( ! add_dynui_item ( ui, name, menu->items[i].label, 0, 0 ) ) {
			rc = -ENOMEM;
			goto done;
		}
		items[i].description = menu->items[i].description;
	}

	if ( gfx_ready() || gfx_init ( 0, 0 ) == 0 )
		mpxe_load_assets ( menu, items, &background );
	ui->gfx_background = background;

	while ( 1 ) {
		saved_theme = gfx_theme;
		gfx_theme = ( menu->willow ? gfx_willow_theme : mpxe_test_theme );
		rc = show_menu ( ui, 0, 0, select, &selected );
		gfx_theme = saved_theme;
		if ( rc )
			break;
		i = selected->index;
		if ( ! menu->willow || ! gfx_ready() ) {
			boot_uri = menu->items[i].boot;
			break;
		}

		boot.label = menu->items[i].label;
		boot.background = background;
		boot.icon = items[i].icon;
		previous = gfx_boot_presentation ( &boot );
		rc = mpxe_boot ( menu->items[i].boot );
		if ( rc && rc != -ECANCELED && ! gfx_boot_failure ( rc ) ) {
			gfx_boot_presentation ( previous );
			break;
		}
		gfx_boot_presentation ( previous );
		if ( ! rc )
			break;
		select = selected->name;
	}
	if ( background )
		pixbuf_put ( background );
	for ( i = 0 ; i < menu->count ; i++ ) {
		if ( items[i].icon )
			pixbuf_put ( items[i].icon );
	}
 done:
	destroy_dynui ( ui );
	return ( boot_uri ? mpxe_boot ( boot_uri ) : rc );
}

static int mpxe_exec ( struct image *image ) {
	struct mpxe_parser parser;
	struct mpxe_menu *menu;
	const char *cursor;
	char *source;
	unsigned int line = 1;
	int rc;

	if ( image->len > MPXE_MENU_LIMIT )
		return -E2BIG;
	if ( memchr ( image->data, '\0', image->len ) )
		return -EINVAL;
	source = strndup ( image->data, image->len );
	if ( ! source )
		return -ENOMEM;
	menu = zalloc ( sizeof ( *menu ) );
	if ( ! menu ) {
		free ( source );
		return -ENOMEM;
	}
	parser.next = source;
	rc = mpxe_parse ( &parser, menu );
	if ( rc ) {
		for ( cursor = source ; cursor < parser.next ; cursor++ )
			line += ( *cursor == '\n' );
		printf ( "mPXE menu line %d: %s\n", ( ( int ) line ), strerror ( rc ) );
	} else {
		rc = mpxe_run ( menu );
	}
	free ( menu );
	free ( source );
	return rc;
}

static int mpxe_probe ( struct image *image ) {
	static const char magic[] = "#!mpxe";
	size_t len = ( sizeof ( magic ) - 1 );
	const char *data = image->data;

	if ( image->len <= len || memcmp ( data, magic, len ) != 0 )
		return -ENOEXEC;
	if ( data[len] == '\n' ||
	     ( image->len > ( len + 1 ) && data[len] == '\r' &&
	       data[len + 1] == '\n' ) )
		return 0;
	return -ENOEXEC;
}

struct image_type mpxe_menu_image_type __image_type ( PROBE_NORMAL ) = {
	.name = "mPXE menu",
	.probe = mpxe_probe,
	.exec = mpxe_exec,
};

#endif /* GFX_UI */
