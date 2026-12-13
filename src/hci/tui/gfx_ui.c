FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );
FILE_SECBOOT ( PERMITTED );

#include <ipxe/gfx.h>

#ifdef GFX_UI
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <ipxe/console.h>
#include <ipxe/dynui.h>
#include <ipxe/job.h>
#include <ipxe/jumpscroll.h>
#include <ipxe/keys.h>
#include <ipxe/pixbuf.h>
#include <ipxe/settings.h>
#include <ipxe/timer.h>

enum gfx_view {
	GFX_IDLE, GFX_SPLASH, GFX_MENU, GFX_JOB, GFX_FAILURE,
};

struct gfx_theme gfx_theme = {
	.background = 0x101820, .surface = 0x17232e, .selection = 0x263c50,
	.accent = 0xb4dbf2, .text = 0xedf4f8, .secondary = 0x91a5b4,
	.muted = 0x708696, .success = 0x92c9ac, .warning = 0xe6b873,
	.error = 0xd87575,
};
char gfx_name[64] = "Netboot";

const struct gfx_theme gfx_willow_theme = {
	.background = 0x19231f, .surface = 0x2b3630, .selection = 0x3e4d42,
	.accent = 0xe7eadf, .text = 0xf2f3ed, .secondary = 0xc5cec4,
	.muted = 0x798a7e, .success = 0xa0c9a5, .warning = 0xe6b873,
	.error = 0xf0a39b,
};

static struct {
	unsigned int x, width, top, list_y, footer, rows;
	unsigned int body, heading, row;
} layout;
static struct {
	unsigned int columns, x, y, tile, gap, slots;
} grid;
static enum gfx_view view;
static int diagnostics;
static int splash;
static char splash_title[96], splash_status[96], job_title[128];
static struct dynamic_ui *menu;
static struct jump_scroller painted;
static unsigned long countdown;
static struct job_progress sample;
static unsigned int animation, key_step;
static unsigned long last_frame, last_key, last_log;
static int job_rc;
static const struct gfx_boot_presentation *boot;
static char log_text[2048];
extern const struct setting dmesg_setting;

static void gfx_layout ( void ) {
	unsigned int width = gfx_width();
	unsigned int height = gfx_height();

	layout.width = ( width - 2 * ( width / 12 ) );
	if ( layout.width > 1160 )
		layout.width = 1160;
	layout.x = ( ( width - layout.width ) / 2 );
	layout.top = ( height / 6 );
	layout.footer = ( height - ( height / 14 ) - 20 );
	if ( width >= 1920 && height >= 1000 ) {
		layout.body = 28;
		layout.heading = 40;
		layout.row = 64;
	} else if ( width >= 1600 && height >= 850 ) {
		layout.body = 24;
		layout.heading = 32;
		layout.row = 56;
	} else if ( width >= 1024 && height >= 700 ) {
		layout.body = 20;
		layout.heading = 28;
		layout.row = ( width >= 1280 ? 44 : 40 );
	} else {
		layout.body = 16;
		layout.heading = 24;
		layout.row = 32;
	}
	layout.list_y = ( layout.top + layout.heading + 28 );
	layout.rows = ( ( layout.footer - layout.list_y - 30 ) / layout.row );
}

/** Fill the display with a centered, aspect-preserving crop. */
static void gfx_cover ( const struct pixel_buffer *image, uint32_t color ) {
	unsigned int width = gfx_width();
	unsigned int height = gfx_height();
	unsigned int sw, sh;

	if ( ! image ) {
		gfx_fill ( 0, 0, width, height, color );
		return;
	}
	sw = image->width;
	sh = image->height;
	if ( sw * height > sh * width )
		sw = ( sh * width / height );
	else
		sh = ( sw * height / width );
	if ( ! sw )
		sw = 1;
	if ( ! sh )
		sh = 1;
	gfx_blit ( image, ( image->width - sw ) / 2, ( image->height - sh ) / 2,
		   sw, sh, 0, 0, width, height );
}

static void gfx_background ( int themed ) {
	const struct pixel_buffer *image = gfx_asset_image ( GFX_BACKGROUND );

	if ( themed && view == GFX_MENU && menu->gfx_background )
		gfx_cover ( menu->gfx_background, gfx_theme.background );
	else if ( themed && image )
		gfx_blit ( image, 0, 0, image->width, image->height,
			   0, 0, gfx_width(), gfx_height() );
	else
		gfx_fill ( 0, 0, gfx_width(), gfx_height(), gfx_theme.background );
}

static void gfx_willow_box ( unsigned int x, unsigned int y,
			     unsigned int width, unsigned int height,
			     uint32_t color ) {
	static const unsigned int inset[] = { 6, 4, 2, 1 };
	unsigned int i, edge;

	for ( i = 0 ; i < ( sizeof ( inset ) / sizeof ( inset[0] ) ) ; i++ ) {
		edge = inset[i];
		gfx_fill ( x + edge, y + i, width - 2 * edge, 1, color );
		gfx_fill ( x + edge, y + height - 1 - i, width - 2 * edge, 1, color );
	}
	gfx_fill ( x, y + i, width, height - 2 * i, color );
}

static void gfx_center ( unsigned int x, unsigned int y, unsigned int width,
			 unsigned int size, int bold, uint32_t RGB,
			 const char *text ) {
	unsigned int measured = gfx_measure ( size, bold, text );
	unsigned int pad = ( measured < width ? ( width - measured ) / 2 : 0 );

	gfx_text ( x + pad, y, width - pad, size, bold, RGB, text );
}

static void gfx_willow_icon ( const struct pixel_buffer *icon, unsigned int x,
			      unsigned int y, unsigned int size ) {
	unsigned int longest, width, height;

	if ( icon ) {
		longest = ( icon->width > icon->height ? icon->width : icon->height );
		width = ( ( icon->width * size + longest - 1 ) / longest );
		height = ( ( icon->height * size + longest - 1 ) / longest );
		gfx_blit ( icon, 0, 0, icon->width, icon->height,
			   x + ( size - width ) / 2, y + ( size - height ) / 2,
			   width, height );
		return;
	}

	/* Computer glyph for entries without an icon. */
	x += ( size - 36 ) / 2;
	y += ( size - 30 ) / 2;
	gfx_fill ( x, y, 36, 2, gfx_willow_theme.secondary );
	gfx_fill ( x, y + 23, 36, 2, gfx_willow_theme.secondary );
	gfx_fill ( x, y + 2, 2, 21, gfx_willow_theme.secondary );
	gfx_fill ( x + 34, y + 2, 2, 21, gfx_willow_theme.secondary );
	gfx_fill ( x + 17, y + 25, 2, 4, gfx_willow_theme.secondary );
	gfx_fill ( x + 11, y + 29, 14, 2, gfx_willow_theme.secondary );
}

static void gfx_grid_layout ( void ) {
	unsigned int width = gfx_width();
	unsigned int space = ( width - 2 * ( width / 14 ) );
	unsigned int pitch;

	grid.gap = ( width / 50 );
	grid.columns = ( ( space + grid.gap ) / ( 176 + grid.gap ) );
	if ( grid.columns > 7 )
		grid.columns = 7;
	grid.tile = ( width >= 1760 ? width / 10 : 176 );
	if ( grid.tile > 250 )
		grid.tile = 250;
	pitch = ( grid.tile + grid.gap );
	grid.x = ( ( width - grid.columns * pitch + grid.gap ) / 2 );
	grid.y = ( gfx_height() / 8 + 20 );
	grid.slots = ( ( layout.footer - grid.y ) / pitch ) * grid.columns;
}

static void gfx_grid_tile ( const struct jump_scroller *scroll,
			    unsigned int index ) {
	const struct gfx_menu_item *presentation = &menu->gfx_items[index];
	struct dynamic_item *item = dynui_item ( menu, index );
	unsigned int offset = ( index - scroll->first );
	unsigned int pitch = ( grid.tile + grid.gap );
	unsigned int x = ( grid.x + ( offset % grid.columns ) * pitch );
	unsigned int y = ( grid.y + ( offset / grid.columns ) * pitch );
	unsigned int size = ( grid.tile >= 190 ? 20 : 18 );
	unsigned int icon_size = ( presentation->icon ? grid.tile / 2 : 64 );
	unsigned int label_width = ( grid.tile - 20 );
	unsigned int label_y = ( y + grid.tile - 40 );
	unsigned int dots;
	int selected = ( index == scroll->current );

	if ( selected ) {
		gfx_willow_box ( x, y, grid.tile, grid.tile, gfx_theme.accent );
		gfx_willow_box ( x + 2, y + 2, grid.tile - 4, grid.tile - 4,
				 gfx_theme.selection );
	} else {
		gfx_willow_box ( x, y, grid.tile, grid.tile, gfx_theme.surface );
	}
	gfx_willow_icon ( presentation->icon, x + ( grid.tile - icon_size ) / 2,
			  y + ( grid.tile - icon_size ) / 2 - 10, icon_size );
	if ( gfx_measure ( size, 0, item->text ) <= label_width ) {
		gfx_center ( x + 10, label_y, label_width, size, 0,
			     gfx_theme.text, item->text );
	} else {
		dots = gfx_measure ( size, 0, "..." );
		gfx_text ( x + 10, label_y, label_width - dots, size, 0,
			   gfx_theme.text, item->text );
		gfx_text ( x + 10 + label_width - dots, label_y, dots, size, 0,
			   gfx_theme.text, "..." );
	}
}

static void gfx_draw_grid ( const struct jump_scroller *scroll, int full ) {
	unsigned int end = ( scroll->first + scroll->rows );
	unsigned int index;
	char page[48];

	if ( end > scroll->count )
		end = scroll->count;
	if ( full || scroll->first != painted.first ) {
		gfx_cover ( menu->gfx_background, gfx_theme.background );
		gfx_text ( grid.x, grid.y - 37, gfx_width() - 2 * grid.x,
			   20, 1, gfx_theme.text, menu->title );
		gfx_willow_box ( grid.x, layout.footer, 352, 35,
				 gfx_theme.background );
		gfx_text ( grid.x + 12, layout.footer + 9, 328, 14, 0,
			   gfx_theme.secondary,
			   "Arrows   Enter Boot   Esc Exit   F2 Diagnostics" );
		if ( scroll->first || end < scroll->count ) {
			snprintf ( page, sizeof ( page ), "%d-%d of %d",
				   ( ( int ) ( scroll->first + 1 ) ), ( ( int ) end ),
				   ( ( int ) scroll->count ) );
			gfx_willow_box ( gfx_width() - grid.x - 118,
					 layout.footer, 118, 35, gfx_theme.background );
			gfx_center ( gfx_width() - grid.x - 118, layout.footer + 9,
				     118, 14, 0, gfx_theme.secondary, page );
		}
		for ( index = scroll->first ; index < end ; index++ )
			gfx_grid_tile ( scroll, index );
	} else if ( scroll->current != painted.current ) {
		gfx_grid_tile ( scroll, painted.current );
		gfx_grid_tile ( scroll, scroll->current );
	}
}

static void gfx_brand ( void ) {
	const struct pixel_buffer *logo = gfx_asset_image ( GFX_LOGO );
	unsigned int y = ( layout.top - 50 );
	unsigned int width = 12;

	if ( logo ) {
		width = ( logo->width * 30 / logo->height );
		if ( width > 180 )
			width = 180;
		gfx_blit ( logo, 0, 0, logo->width, logo->height,
			   layout.x, y, width, 30 );
	} else {
		gfx_fill ( layout.x, y + 9, width, 12, gfx_theme.accent );
	}
	if ( view != GFX_SPLASH || strcmp ( splash_title, gfx_name ) != 0 )
		gfx_text ( layout.x + width + 10, y + 5, layout.width - width - 10,
			   16, 0, gfx_theme.accent, gfx_name );
}

static void gfx_footer ( const char *keys ) {
	gfx_fill ( layout.x, layout.footer, layout.width, 1, gfx_theme.muted );
	gfx_text ( layout.x, layout.footer + 10, layout.width, 14, 0,
		   gfx_theme.secondary, keys );
}

static void gfx_show_log ( int full ) {
	unsigned int rows = ( ( layout.footer - layout.list_y ) / 20 );
	unsigned int y = layout.list_y;
	char *line, *end, *next, *p;

	if ( fetch_string_setting ( NULL, &dmesg_setting, log_text,
				     sizeof ( log_text ) ) < 0 )
		log_text[0] = '\0';
	end = ( log_text + strlen ( log_text ) );
	line = end;
	while ( line > log_text && rows ) {
		if ( *--line == '\n' && line != end - 1 && ! --rows ) {
			line++;
			break;
		}
	}
	if ( full ) {
		gfx_background ( 0 );
		gfx_text ( layout.x, layout.top, layout.width, layout.heading,
			   1, gfx_theme.text, "Diagnostics" );
		gfx_footer ( "F2  Return" );
	} else {
		gfx_fill ( layout.x, y, layout.width, layout.footer - y,
			   gfx_theme.background );
	}
	while ( line < end && y < layout.footer ) {
		next = strchr ( line, '\n' );
		if ( ! next )
			next = end;
		for ( p = line ; p < next ; p++ ) {
			if ( ( ( unsigned char ) *p ) < ' ' )
				*p = ' ';
		}
		*next = '\0';
		gfx_text ( layout.x, y, layout.width, 14, 0, gfx_theme.text, line );
		line = ( next < end ? next + 1 : end );
		y += 20;
	}
	last_log = currticks();
}

static void gfx_menu_row ( const struct jump_scroller *scroll,
			   unsigned int index, unsigned long timeout ) {
	const struct gfx_menu_item *presentation;
	const struct pixel_buffer *atlas;
	const struct pixel_buffer *image;
	struct dynamic_item *item = dynui_item ( menu, index );
	unsigned int y = ( layout.list_y + ( index - scroll->first ) * layout.row );
	unsigned int text_y = ( y + ( layout.row - layout.body ) / 2 );
	unsigned int x = ( layout.x + 18 );
	unsigned int width = ( layout.width - 36 );
	unsigned int timer_width, columns;
	unsigned int icon_width, icon_height, longest;
	int selected = ( index == scroll->current );
	char timer[24];
	int icon;

	if ( ! item )
		return;
	presentation = ( menu->gfx_items ? &menu->gfx_items[index] : NULL );
	gfx_fill ( layout.x, y, layout.width, layout.row,
		   selected ? gfx_theme.selection : gfx_theme.surface );
	if ( selected ) {
		gfx_fill ( layout.x, y + 4, 3, layout.row - 8, gfx_theme.accent );
		if ( timeout ) {
			snprintf ( timer, sizeof ( timer ), "%lds",
				   ( ( long ) ( ( timeout - 1 ) / TICKS_PER_SEC + 1 ) ) );
			timer_width = gfx_measure ( 16, 0, timer );
			gfx_text ( x + width - timer_width, text_y, timer_width,
				   16, 0, gfx_theme.accent, timer );
			width -= ( timer_width + 18 );
		}
	}
	if ( presentation ) {
		image = presentation->icon;
		if ( image ) {
			longest = ( image->width > image->height ?
				    image->width : image->height );
			icon_width = ( ( image->width * 24 + longest - 1 ) / longest );
			icon_height = ( ( image->height * 24 + longest - 1 ) / longest );
			gfx_blit ( image, 0, 0, image->width, image->height,
				   x + ( 24 - icon_width ) / 2,
				   y + ( layout.row - icon_height ) / 2,
				   icon_width, icon_height );
		}
		x += 36;
		width -= 36;
		if ( presentation->description ) {
			text_y = ( y + ( layout.row - layout.body - 18 ) / 2 );
			gfx_text ( x, text_y + layout.body + 2, width, 14, 0,
				   gfx_theme.secondary, presentation->description );
		}
	} else if ( ( atlas = gfx_asset_image ( GFX_ICONS ) ) && item->name &&
		    ( ( icon = gfx_asset_icon ( item->name ) ) >= 0 ) ) {
		columns = ( atlas->width / 32 );
		gfx_blit ( atlas, ( icon % columns ) * 32, ( icon / columns ) * 32,
			   32, 32, x, y + ( layout.row - 24 ) / 2, 24, 24 );
		x += 36;
		width -= 36;
	}
	gfx_text ( x, text_y, width, layout.body, 0,
		   item->name ? gfx_theme.text : gfx_theme.secondary, item->text );
}

static void gfx_draw_menu ( const struct jump_scroller *scroll,
			    unsigned long timeout, int full ) {
	unsigned int end = ( scroll->first + scroll->rows );
	unsigned int index, y;
	char page[48];

	if ( menu->gfx_grid ) {
		gfx_draw_grid ( scroll, full );
		painted = *scroll;
		countdown = timeout;
		return;
	}
	/* A partial last page must erase rows from the previous page. */
	if ( scroll->first != painted.first && end > scroll->count )
		full = 1;
	if ( full ) {
		gfx_background ( 1 );
		gfx_brand();
		gfx_text ( layout.x, layout.top, layout.width, layout.heading,
			   1, gfx_theme.text, menu->title );
		gfx_footer ( "Up / Down   Enter  Boot   Esc  Cancel   F2  Diagnostics" );
	}
	if ( full || scroll->first != painted.first ) {
		for ( index = scroll->first ; index < end ; index++ )
			gfx_menu_row ( scroll, index, timeout );
		y = ( layout.list_y + ( scroll->rows * layout.row ) );
		gfx_fill ( layout.x, y, layout.width, 24, gfx_theme.background );
		if ( scroll->first || end < scroll->count ) {
			snprintf ( page, sizeof ( page ), "%d-%d of %d",
				   ( ( int ) ( scroll->first + 1 ) ),
				   ( ( int ) ( end < scroll->count ? end : scroll->count ) ),
				   ( ( int ) scroll->count ) );
			gfx_text ( layout.x, y + 3, layout.width, 14, 0,
				   gfx_theme.secondary, page );
		}
	} else if ( scroll->current != painted.current || timeout != countdown ) {
		if ( scroll->current != painted.current )
			gfx_menu_row ( scroll, painted.current, timeout );
		gfx_menu_row ( scroll, scroll->current, timeout );
	}
	painted = *scroll;
	countdown = timeout;
}

static void gfx_draw_job ( int full ) {
	const struct gfx_theme *theme = &gfx_theme;
	unsigned int x = layout.x;
	unsigned int width = layout.width;
	unsigned int y = ( layout.list_y + 55 );
	unsigned int bar = ( layout.width > 650 ? 650 : layout.width );
	unsigned int extent, offset, percent;
	unsigned long done, total;
	const char *title;
	const char *message;
	char detail[96];
	int willow = ( boot && view != GFX_SPLASH );
	int download = ( ! strncmp ( job_title, "http://", 7 ) ||
			 ! strncmp ( job_title, "https://", 8 ) );

	if ( willow ) {
		unsigned int panel_width = 520;
		unsigned int panel_height = 248;
		unsigned int left = ( ( gfx_width() - panel_width ) / 2 );
		unsigned int top = ( ( gfx_height() - panel_height ) / 2 );

		theme = &gfx_willow_theme;
		x = ( left + 34 );
		width = bar = ( panel_width - 68 );
		y = ( top + 157 );
		if ( full ) {
			gfx_cover ( boot->background, theme->background );
			gfx_willow_box ( left, top, panel_width, panel_height,
					 theme->surface );
			gfx_center ( x, top + 21, width, 24, 1, theme->text,
				     ( view == GFX_FAILURE ? "Boot failed" : "Booting" ) );
			gfx_willow_icon ( boot->icon, left + ( panel_width - 56 ) / 2,
					  top + 55, 56 );
			gfx_center ( x, top + 121, width, 18, 0, theme->text,
				     boot->label );
			gfx_center ( x, top + 211, width, 14, 0, theme->secondary,
				     ( view == GFX_FAILURE ?
				       "Enter / Esc  Return   F2  Diagnostics" :
				       "Ctrl+C  Cancel   F2  Diagnostics" ) );
		}
	} else if ( full ) {
		gfx_background ( 1 );
		gfx_brand();
		title = ( view == GFX_SPLASH ? splash_title : job_title );
		if ( download && view != GFX_SPLASH )
			title = ( view == GFX_FAILURE ? "Download failed" : "Downloading" );
		gfx_text ( layout.x, layout.top + 45, layout.width, layout.heading,
			   1, gfx_theme.text, title );
		if ( download && view != GFX_SPLASH ) {
			gfx_text ( layout.x, layout.top + 52 + layout.heading, layout.width,
				   16, 0, gfx_theme.secondary, job_title );
		}
		if ( view == GFX_JOB )
			gfx_footer ( "Ctrl+C  Cancel   F2  Diagnostics" );
	}
	gfx_fill ( x, y, bar, 10, ( willow ? theme->background : theme->surface ) );
	gfx_fill ( x, y + 16, width, 25, ( willow ? theme->surface : theme->background ) );
	if ( view == GFX_FAILURE ) {
		gfx_fill ( x, y, bar, 3, theme->error );
		gfx_text ( x, y + 17, width, 16, 0, theme->error, strerror ( job_rc ) );
		return;
	}
	if ( view == GFX_JOB && sample.verified_total && sample.total ) {
		total = sample.total;
		done = ( sample.completed > total ? total : sample.completed );
		while ( total > ( UINT_MAX / bar ) ) {
			total >>= 1;
			done >>= 1;
		}
		extent = ( done * bar / total );
		percent = ( done * 100 / total );
		offset = 0;
		snprintf ( detail, sizeof ( detail ), "%d%%  %ld / %ld KiB",
			   ( ( int ) percent ), ( ( long ) ( sample.completed / 1024 ) ),
			   ( ( long ) ( sample.total / 1024 ) ) );
	} else {
		extent = ( bar / 5 );
		offset = ( ( animation % 24 ) * ( bar - extent ) / 23 );
		message = ( view == GFX_SPLASH ? splash_status : sample.message );
		snprintf ( detail, sizeof ( detail ), "%s", *message ? message : "Working..." );
	}
	gfx_fill ( x + offset, y, extent, 10, ( willow ? theme->success : theme->accent ) );
	gfx_text ( x, y + 17, width, 16, 0, theme->secondary, detail );
}

void gfx_idle ( void ) {
	view = GFX_IDLE;
	diagnostics = 0;
	splash = 0;
	menu = NULL;
	gfx_release();
}

void gfx_splash ( const char *title ) {
	if ( ! gfx_acquire() )
		return;
	view = GFX_SPLASH;
	splash = 1;
	diagnostics = 0;
	animation = 0;
	snprintf ( splash_title, sizeof ( splash_title ), "%s", title );
	splash_status[0] = '\0';
	gfx_layout();
	gfx_draw_job ( 1 );
}

void gfx_status ( const char *text ) {
	if ( ! gfx_ready() || view != GFX_SPLASH )
		return;
	snprintf ( splash_status, sizeof ( splash_status ), "%s", text );
	if ( ! diagnostics )
		gfx_draw_job ( 0 );
}

unsigned int gfx_menu_begin ( struct dynamic_ui *model, unsigned int *columns ) {
	if ( ! gfx_acquire() )
		return 0;
	view = GFX_MENU;
	splash = 0;
	diagnostics = 0;
	menu = model;
	memset ( &painted, 0, sizeof ( painted ) );
	gfx_layout();
	*columns = 1;
	if ( menu->gfx_grid ) {
		gfx_grid_layout();
		*columns = grid.columns;
		return grid.slots;
	}
	if ( menu->gfx_items && layout.row < ( layout.body + 26 ) ) {
		layout.row = ( layout.body + 26 );
		layout.rows = ( ( layout.footer - layout.list_y - 30 ) / layout.row );
	}
	return layout.rows;
}

void gfx_menu_draw ( const struct jump_scroller *scroll, unsigned long timeout ) {
	if ( diagnostics ) {
		painted = *scroll;
		countdown = timeout;
	} else {
		gfx_draw_menu ( scroll, timeout, ! painted.rows );
	}
}

void gfx_diagnostics ( void ) {
	if ( ! gfx_ready() || view == GFX_IDLE )
		return;
	diagnostics = ! diagnostics;
	if ( diagnostics )
		gfx_show_log ( 1 );
	else if ( view == GFX_MENU )
		gfx_draw_menu ( &painted, countdown, 1 );
	else
		gfx_draw_job ( 1 );
}

void gfx_job_begin ( const char *title ) {
	if ( ! gfx_acquire() )
		return;
	view = GFX_JOB;
	last_frame = currticks();
	key_step = animation = 0;
	memset ( &sample, 0, sizeof ( sample ) );
	snprintf ( job_title, sizeof ( job_title ), "%s", title );
	gfx_layout();
	if ( ! diagnostics )
		gfx_draw_job ( 1 );
}

void gfx_job_update ( const struct job_progress *progress, unsigned long now ) {
	if ( ! gfx_ready() || view != GFX_JOB ||
	     ( now - last_frame ) < ( ( TICKS_PER_SEC + 9 ) / 10 ) )
		return;
	last_frame = now;
	if ( diagnostics ) {
		sample = *progress;
		if ( ( now - last_log ) >= TICKS_PER_SEC )
			gfx_show_log ( 0 );
	} else if ( ! progress->verified_total || progress->total != sample.total ||
		    progress->completed != sample.completed ) {
		sample = *progress;
		animation++;
		gfx_draw_job ( 0 );
	}
}

void gfx_job_end ( int rc ) {
	if ( ! gfx_ready() || view != GFX_JOB )
		return;
	if ( rc ) {
		job_rc = rc;
		view = GFX_FAILURE;
		if ( diagnostics )
			gfx_show_log ( 0 );
		else
			gfx_draw_job ( 1 );
	} else if ( splash ) {
		view = GFX_SPLASH;
		if ( ! diagnostics )
			gfx_draw_job ( 1 );
	} else {
		gfx_idle();
	}
}

/** Set the boot artwork for a structured menu's image execution. */
const struct gfx_boot_presentation *
gfx_boot_presentation ( const struct gfx_boot_presentation *presentation ) {
	const struct gfx_boot_presentation *previous = boot;

	boot = presentation;
	return previous;
}

/** Acknowledge a failed graphical boot before returning to the catalogue. */
int gfx_boot_failure ( int rc ) {
	int key;

	if ( ! gfx_acquire() )
		return 0;
	view = GFX_FAILURE;
	splash = 0;
	diagnostics = 0;
	job_rc = rc;
	gfx_layout();
	gfx_draw_job ( 1 );
	do {
		key = getkey ( 0 );
		if ( key == KEY_F2 )
			gfx_diagnostics();
	} while ( key != CR && key != LF && key != ESC && key != CTRL_C );
	gfx_idle();
	return 1;
}

void gfx_job_key ( int key, unsigned long now ) {
	static const char f2[] = "\033[12~";

	if ( ! gfx_ready() || view != GFX_JOB )
		return;
	if ( ( now - last_key ) > ( TICKS_PER_SEC / 2 ) )
		key_step = 0;
	if ( key == f2[key_step] ) {
		key_step++;
		if ( ! f2[key_step] ) {
			key_step = 0;
			gfx_diagnostics();
		}
	} else {
		key_step = ( key == ESC );
	}
	last_key = now;
}
#endif /* GFX_UI */
