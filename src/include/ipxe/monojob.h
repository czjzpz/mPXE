#ifndef _IPXE_MONOJOB_H
#define _IPXE_MONOJOB_H

/** @file
 *
 * Single foreground job
 *
 */

FILE_LICENCE ( GPL2_OR_LATER_OR_UBDL );
FILE_SECBOOT ( PERMITTED );

struct interface;

extern struct interface monojob;

extern int monojob_wait ( const char *string, unsigned long timeout );
extern int monojob_wait_deadline ( const char *string, unsigned long duration );

#endif /* _IPXE_MONOJOB_H */
