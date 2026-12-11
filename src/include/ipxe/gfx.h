#ifndef _IPXE_GFX_H
#define _IPXE_GFX_H

FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );
FILE_SECBOOT ( PERMITTED );

#include <stddef.h>
#include <stdint.h>
#include <config/general.h>

struct fbcon;
struct fbcon_geometry;
struct fbcon_colour_map;
struct dynamic_ui;
struct jump_scroller;
struct job_progress;
struct pixel_buffer;

struct gfx_theme {
	unsigned int background, surface, selection, accent;
	unsigned int text, secondary, muted, success, warning, error;
};

struct gfx_menu_item {
	const char *description;
	struct pixel_buffer *icon;
};

struct gfx_boot_presentation {
	const char *label;
	const struct pixel_buffer *background;
	const struct pixel_buffer *icon;
};

enum gfx_asset {
	GFX_LOGO, GFX_BACKGROUND, GFX_ICONS, GFX_ASSET_COUNT,
};

#ifdef GFX_UI
extern struct gfx_theme gfx_theme;
extern const struct gfx_theme gfx_willow_theme;
extern char gfx_name[64];
extern int gfx_validate ( void *base, size_t aperture,
			  const struct fbcon_geometry *pixel,
			  const struct fbcon_colour_map *map );
extern void gfx_attach ( struct fbcon *fbcon );
extern void gfx_detach ( struct fbcon *fbcon );
extern int gfx_owns ( const struct fbcon *fbcon );
extern int gfx_acquire ( void );
extern void gfx_release ( void );
extern int gfx_init ( unsigned int width, unsigned int height );
extern void gfx_off ( void );
extern int gfx_ready ( void );
extern unsigned int gfx_width ( void );
extern unsigned int gfx_height ( void );
extern void gfx_fill ( unsigned int x, unsigned int y, unsigned int w,
		       unsigned int h, uint32_t rgb );
extern void gfx_alpha ( unsigned int x, unsigned int y, unsigned int w,
			unsigned int h, unsigned int max_width, uint32_t rgb,
			const uint8_t *mask );
extern void gfx_blit ( const struct pixel_buffer *src, unsigned int sx,
		       unsigned int sy, unsigned int sw, unsigned int sh,
		       unsigned int x, unsigned int y, unsigned int w,
		       unsigned int h );
extern unsigned int gfx_measure ( unsigned int size, int bold,
				  const char *text );
extern void gfx_text ( unsigned int x, unsigned int y, unsigned int width,
		       unsigned int size, int bold, uint32_t rgb,
		       const char *text );
extern void gfx_idle ( void );
extern void gfx_splash ( const char *title );
extern void gfx_status ( const char *text );
extern unsigned int gfx_menu_begin ( struct dynamic_ui *menu,
				     unsigned int *columns );
extern void gfx_menu_draw ( const struct jump_scroller *scroll,
			    unsigned long timeout );
extern void gfx_diagnostics ( void );
extern void gfx_job_begin ( const char *title );
extern void gfx_job_key ( int key, unsigned long now );
extern void gfx_job_update ( const struct job_progress *progress,
			     unsigned long now );
extern void gfx_job_end ( int rc );
extern const struct gfx_boot_presentation *
gfx_boot_presentation ( const struct gfx_boot_presentation *presentation );
extern int gfx_boot_failure ( int rc );
extern const struct pixel_buffer * gfx_asset_image ( enum gfx_asset slot );
extern int gfx_asset_icon ( const char *name );
extern int gfx_asset_load ( enum gfx_asset slot, const char *uri,
			    int count, char **names );
extern int gfx_load_menu_icon ( const char *uri, unsigned long duration,
				struct pixel_buffer **pixels );
extern int gfx_load_menu_background ( const char *uri, unsigned long duration,
				      struct pixel_buffer **pixels );
extern void gfx_assets_clear ( void );
#else
static inline void gfx_idle ( void ) {}
#endif

#endif /* _IPXE_GFX_H */
