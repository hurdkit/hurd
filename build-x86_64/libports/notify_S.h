#ifndef	_notify_server_
#define	_notify_server_

/* Module notify */

#include <mach/kern_return.h>
#include <mach/port.h>
#include <mach/message.h>

#include <mach/mig_errors.h>
#include <mach/std_types.h>
#include "libports/mig-decls.h"

/* SimpleRoutine mach_notify_port_deleted */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ports_do_mach_notify_port_deleted
(
	port_info_t notify,
	mach_port_name_t name
);

/* SimpleRoutine mach_notify_msg_accepted */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ports_do_mach_notify_msg_accepted
(
	port_info_t notify,
	mach_port_name_t name
);

/* SimpleRoutine mach_notify_port_destroyed */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ports_do_mach_notify_port_destroyed
(
	port_info_t notify,
	mach_port_t rights
);

/* SimpleRoutine mach_notify_no_senders */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ports_do_mach_notify_no_senders
(
	port_info_t notify,
	mach_port_mscount_t mscount
);

/* SimpleRoutine mach_notify_send_once */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ports_do_mach_notify_send_once
(
	port_info_t notify
);

/* SimpleRoutine mach_notify_dead_name */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ports_do_mach_notify_dead_name
(
	port_info_t notify,
	mach_port_name_t name
);

extern mig_routine_t ports_notify_server_routines[];
static __inline mig_routine_t ports_notify_server_routine
	(const mach_msg_header_t *InHeadP)
{
	int msgh_id;

	msgh_id = InHeadP->msgh_id - 64;

	if ((msgh_id > 8) || (msgh_id < 0))
		return 0;

	return ports_notify_server_routines[msgh_id];
}

#endif	/* not defined(_notify_server_) */
