FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );
FILE_SECBOOT ( PERMITTED );

#include <ipxe/gfx.h>

#ifdef GFX_UI
#include <errno.h>
#include <getopt.h>
#include <stdio.h>
#include <string.h>
#include <ipxe/command.h>
#include <ipxe/parseopt.h>
#include <ipxe/vsprintf.h>

struct gfx_init_options {
	unsigned int width, height;
};

static struct option_descriptor init_opts[] = {
	OPTION_DESC ( "width", 'x', required_argument, struct gfx_init_options,
		      width, parse_integer ),
	OPTION_DESC ( "height", 'y', required_argument, struct gfx_init_options,
		      height, parse_integer ),
};

static struct command_descriptor init_cmd =
	COMMAND_DESC ( struct gfx_init_options, init_opts, 0, 0, "" );

static int gfx_init_exec ( int argc, char **argv ) {
	struct gfx_init_options opts;
	int rc;

	if ( ( rc = parse_options ( argc, argv, &init_cmd, &opts ) ) != 0 )
		return rc;
	if ( ( ! opts.width ) != ( ! opts.height ) ||
	     opts.width > 8192 || opts.height > 8192 )
		return -EINVAL;
	return gfx_init ( opts.width, opts.height );
}

struct gfx_theme_options {
	struct gfx_theme palette;
	char *name;
};

static int parse_rgb ( char *text, unsigned int *colour ) {
	int rc;

	if ( ( rc = parse_integer ( text, colour ) ) != 0 )
		return rc;
	return ( *colour > 0xffffff ? -ERANGE : 0 );
}

static struct option_descriptor theme_opts[] = {
	OPTION_DESC ( "name", 'n', required_argument, struct gfx_theme_options,
		      name, parse_string ),
	OPTION_DESC ( "background", 'b', required_argument, struct gfx_theme_options,
		      palette.background, parse_rgb ),
	OPTION_DESC ( "surface", 'u', required_argument, struct gfx_theme_options,
		      palette.surface, parse_rgb ),
	OPTION_DESC ( "selection", 's', required_argument, struct gfx_theme_options,
		      palette.selection, parse_rgb ),
	OPTION_DESC ( "accent", 'a', required_argument, struct gfx_theme_options,
		      palette.accent, parse_rgb ),
	OPTION_DESC ( "text", 't', required_argument, struct gfx_theme_options,
		      palette.text, parse_rgb ),
	OPTION_DESC ( "secondary", 'd', required_argument, struct gfx_theme_options,
		      palette.secondary, parse_rgb ),
};

static struct command_descriptor theme_cmd =
	COMMAND_DESC ( struct gfx_theme_options, theme_opts, 0, 0, "" );

static int gfx_theme_exec ( int argc, char **argv ) {
	struct gfx_theme_options opts = { .palette = gfx_theme };
	int rc;

	if ( ( rc = reparse_options ( argc, argv, &theme_cmd, &opts ) ) != 0 )
		return rc;
	if ( opts.name ) {
		if ( strlen ( opts.name ) >= sizeof ( gfx_name ) )
			return -E2BIG;
		snprintf ( gfx_name, sizeof ( gfx_name ), "%s", opts.name );
	}
	gfx_theme = opts.palette;
	return 0;
}

struct gfx_text_options {
	char *text;
};

static struct option_descriptor splash_opts[] = {
	OPTION_DESC ( "title", 't', required_argument, struct gfx_text_options,
		      text, parse_string ),
};

static struct option_descriptor status_opts[] = {
	OPTION_DESC ( "text", 't', required_argument, struct gfx_text_options,
		      text, parse_string ),
};

static struct command_descriptor splash_cmd =
	COMMAND_DESC ( struct gfx_text_options, splash_opts, 0, MAX_ARGUMENTS, "" );

static struct command_descriptor status_cmd =
	COMMAND_DESC ( struct gfx_text_options, status_opts, 0, MAX_ARGUMENTS, "" );

static int gfx_text_exec ( int argc, char **argv, int splash ) {
	struct gfx_text_options opts;
	struct command_descriptor *cmd = ( splash ? &splash_cmd : &status_cmd );
	char text[96];
	const char *message = text;
	size_t used;
	int rc;

	if ( ( rc = parse_options ( argc, argv, cmd, &opts ) ) != 0 )
		return rc;
	if ( ! gfx_ready() )
		return -ENOTSUP;
	if ( ! opts.text ) {
		if ( ! splash || optind < argc )
			return -EINVAL;
		gfx_splash ( gfx_name );
		return 0;
	}
	used = ssnprintf ( text, sizeof ( text ), "%s", opts.text );
	for ( ; optind < argc && used < ( sizeof ( text ) - 1 ) ; optind++ ) {
		used += ssnprintf ( ( text + used ), ( sizeof ( text ) - used ),
				    " %s", argv[optind] );
	}
	if ( used >= 2 && ( text[0] == '"' || text[0] == '\'' ) &&
	     text[used - 1] == text[0] ) {
		text[used - 1] = '\0';
		message++;
	}
	if ( splash )
		gfx_splash ( message );
	else
		gfx_status ( message );
	return 0;
}

static int gfx_asset_exec ( int argc, char **argv ) {
	enum gfx_asset slot;

	if ( argc < 3 )
		return -EINVAL;
	if ( strcmp ( argv[1], "logo" ) == 0 )
		slot = GFX_LOGO;
	else if ( strcmp ( argv[1], "background" ) == 0 )
		slot = GFX_BACKGROUND;
	else if ( strcmp ( argv[1], "icons" ) == 0 )
		slot = GFX_ICONS;
	else
		return -EINVAL;
	return gfx_asset_load ( slot, argv[2], argc - 3, &argv[3] );
}

static int gfx_exec ( int argc, char **argv ) {
	const char *command;
	int rc;

	if ( argc < 2 ) {
		printf ( "Usage: gfx <init|theme|splash|status|asset|off>\n" );
		return -EINVAL;
	}
	command = argv[1];
	argc--;
	argv++;

	if ( strcmp ( command, "init" ) == 0 )
		rc = gfx_init_exec ( argc, argv );
	else if ( strcmp ( command, "theme" ) == 0 )
		rc = gfx_theme_exec ( argc, argv );
	else if ( strcmp ( command, "splash" ) == 0 )
		rc = gfx_text_exec ( argc, argv, 1 );
	else if ( strcmp ( command, "status" ) == 0 )
		rc = gfx_text_exec ( argc, argv, 0 );
	else if ( strcmp ( command, "asset" ) == 0 )
		rc = gfx_asset_exec ( argc, argv );
	else if ( strcmp ( command, "off" ) == 0 && argc == 1 ) {
		gfx_off();
		rc = 0;
	} else {
		rc = -EINVAL;
	}
	if ( rc )
		printf ( "gfx %s: %s\n", command, strerror ( rc ) );
	return rc;
}

COMMAND ( gfx, gfx_exec );
#endif /* GFX_UI */
