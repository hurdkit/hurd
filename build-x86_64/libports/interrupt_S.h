#ifndef	_interrupt_server_
#define	_interrupt_server_

/* Module interrupt */

#include <mach/kern_return.h>
#include <mach/port.h>
#include <mach/message.h>

#include <mach/mig_errors.h>
#include <hurd/ports.h>
#include <mach/std_types.h>
#include <mach/mach_types.h>
#include <device/device_types.h>
#include <device/net_status.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/resource.h>
#include <sys/utsname.h>
#include <hurd/hurd_types.h>
#include <fcntl.h>
#include "libports/mig-decls.h"

/* Routine interrupt_operation */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ports_S_interrupt_operation
(
	port_info_t object,
	mach_port_seqno_t seqno
);

extern mig_routine_t ports_interrupt_server_routines[];
static __inline mig_routine_t ports_interrupt_server_routine
	(const mach_msg_header_t *InHeadP)
{
	int msgh_id;

	msgh_id = InHeadP->msgh_id - 33000;

	if ((msgh_id > 0) || (msgh_id < 0))
		return 0;

	return ports_interrupt_server_routines[msgh_id];
}

#endif	/* not defined(_interrupt_server_) */
