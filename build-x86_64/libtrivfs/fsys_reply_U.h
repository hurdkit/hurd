#ifndef	_fsys_reply_user_
#define	_fsys_reply_user_

/* Module fsys_reply */

#include <mach/kern_return.h>
#include <mach/port.h>
#include <mach/message.h>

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

/* SimpleRoutine fsys_startup_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_startup_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code,
	mach_port_t realnode,
	mach_msg_type_name_t realnodePoly
);

/* SimpleRoutine fsys_goaway_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_goaway_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code
);

/* SimpleRoutine fsys_getroot_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_getroot_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code,
	retry_type do_retry,
	const_string_t retry_name,
	mach_port_t file,
	mach_msg_type_name_t filePoly
);

/* SimpleRoutine fsys_getfile_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_getfile_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code,
	mach_port_t file,
	mach_msg_type_name_t filePoly
);

/* SimpleRoutine fsys_syncfs_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_syncfs_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code
);

/* SimpleRoutine fsys_set_options_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_set_options_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code
);

/* SimpleRoutine fsys_getpriv_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_getpriv_reply
(
	mach_port_t reply_port_,
	mach_msg_type_name_t reply_port_Poly,
	kern_return_t return_code,
	mach_port_t host_priv,
	mach_msg_type_name_t host_privPoly,
	mach_port_t device_master,
	mach_msg_type_name_t device_masterPoly,
	mach_port_t fstask,
	mach_msg_type_name_t fstaskPoly
);

/* SimpleRoutine fsys_init_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_init_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code
);

/* SimpleRoutine fsys_forward_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_forward_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code
);

/* SimpleRoutine fsys_get_options_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_get_options_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code,
	const_data_t options,
	mach_msg_type_number_t optionsCnt
);

/* SimpleRoutine fsys_get_children_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_get_children_reply
(
	fsys_t server,
	kern_return_t return_code,
	const_data_t children,
	mach_msg_type_number_t childrenCnt
);

/* SimpleRoutine fsys_get_source_reply */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t fsys_get_source_reply
(
	fsys_t server,
	kern_return_t return_code,
	const_string_t source
);

#endif	/* not defined(_fsys_reply_user_) */
