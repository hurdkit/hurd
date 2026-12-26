#ifndef	_startup_notify_server_
#define	_startup_notify_server_

/* Module startup_notify */

#include <mach/kern_return.h>
#include <mach/port.h>
#include <mach/message.h>

#include <mach/mig_errors.h>
#include <hurd/ports.h>
#include <mach/std_types.h>
#include <mach/mach_types.h>
#include "libmachdev/mig-decls.h"
#include <device/device_types.h>
#include <device/net_status.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/resource.h>
#include <sys/utsname.h>
#include <hurd/hurd_types.h>
#include <fcntl.h>

/* Routine startup_dosync */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t S_startup_dosync
(
	mach_port_t notify_port
);

extern mig_routine_t startup_notify_server_routines[];
static __inline mig_routine_t startup_notify_server_routine
	(const mach_msg_header_t *InHeadP)
{
	int msgh_id;

	msgh_id = InHeadP->msgh_id - 29500;

	if ((msgh_id > 0) || (msgh_id < 0))
		return 0;

	return startup_notify_server_routines[msgh_id];
}

#endif	/* not defined(_startup_notify_server_) */
