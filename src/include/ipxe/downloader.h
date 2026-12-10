#ifndef _IPXE_DOWNLOADER_H
#define _IPXE_DOWNLOADER_H

/** @file
 *
 * Image downloader
 *
 */

FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );
FILE_SECBOOT ( PERMITTED );

#include <stddef.h>

struct interface;
struct image;

extern int create_downloader ( struct interface *job, struct image *image );
extern int create_downloader_bounded ( struct interface *job,
				       struct image *image, size_t limit );

#endif /* _IPXE_DOWNLOADER_H */
