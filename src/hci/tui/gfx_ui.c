FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );
FILE_SECBOOT ( PERMITTED );

#include <ipxe/gfx.h>

#ifdef GFX_UI
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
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

static struct {
	unsigned int x, width, top, list_y, footer, rows;
	unsigned int body, heading, row;
} layout;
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

static void gfx_background ( int themed ) {
	const struct pixel_buffer *image = gfx_asset_image ( GFX_BACKGROUND );

	if ( themed && image )
		gfx_blit ( image, 0, 0, image->width, image->height,
			   0, 0, gfx_width(), gfx_height() );
	else
		gfx_fill ( 0, 0, gfx_width(), gfx_height(), gfx_theme.background );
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
	unsigned int y = ( layout.list_y + 55 );
	unsigned int bar = ( layout.width > 650 ? 650 : layout.width );
	unsigned int extent, offset, percent;
	unsigned long done, total;
	const char *title;
	const char *message;
	char detail[96];
	int download = ( ! strncmp ( job_title, "http://", 7 ) ||
			 ! strncmp ( job_title, "https://", 8 ) );

	if ( full ) {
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
	gfx_fill ( layout.x, y, bar, 10, gfx_theme.surface );
	gfx_fill ( layout.x, y + 16, layout.width, 25, gfx_theme.background );
	if ( view == GFX_FAILURE ) {
		gfx_fill ( layout.x, y, bar, 3, gfx_theme.error );
		gfx_text ( layout.x, y + 17, layout.width, 16, 0,
			   gfx_theme.error, strerror ( job_rc ) );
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
	gfx_fill ( layout.x + offset, y, extent, 10, gfx_theme.accent );
	gfx_text ( layout.x, y + 17, layout.width, 16, 0, gfx_theme.secondary, detail );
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

unsigned int gfx_menu_begin ( struct dynamic_ui *model ) {
	if ( ! gfx_acquire() )
		return 0;
	view = GFX_MENU;
	splash = 0;
	diagnostics = 0;
	menu = model;
	memset ( &painted, 0, sizeof ( painted ) );
	gfx_layout();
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
