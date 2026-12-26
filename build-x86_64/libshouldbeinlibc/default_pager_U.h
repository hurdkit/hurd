#ifndef	_default_pager_user_
#define	_default_pager_user_

/* Module default_pager */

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
#include <mach/default_pager_types.h>
#include <hurd/default_pager_types.h>

/* Routine default_pager_object_create */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t default_pager_object_create
(
	mach_port_t default_pager,
	memory_object_t *memory_object,
	vm_size_t object_size
);

/* Routine default_pager_info */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t default_pager_info
(
	mach_port_t default_pager,
	default_pager_info_t *info
);

/* Routine default_pager_objects */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t default_pager_objects
(
	mach_port_t default_pager,
	default_pager_object_array_t *objects,
	mach_msg_type_number_t *objectsCnt,
	mach_port_array_t *ports,
	mach_msg_type_number_t *portsCnt
);

/* Routine default_pager_object_pages */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t default_pager_object_pages
(
	mach_port_t default_pager,
	mach_port_t memory_object,
	default_pager_page_array_t *pages,
	mach_msg_type_number_t *pagesCnt
);

/* Routine default_pager_object_set_size */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t default_pager_object_set_size
(
	mach_port_t memory_object,
	vm_size_t object_size_limit
);

/* Routine default_pager_storage_info */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t default_pager_storage_info
(
	mach_port_t default_pager,
	vm_size_array_t *size,
	mach_msg_type_number_t *sizeCnt,
	vm_size_array_t *free,
	mach_msg_type_number_t *freeCnt,
	data_t *name,
	mach_msg_type_number_t *nameCnt
);

/* Routine default_pager_paging_storage_new */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t default_pager_paging_storage_new
(
	mach_port_t default_pager,
	mach_port_t device_port,
	const_recnum_array_t runs,
	mach_msg_type_number_t runsCnt,
	const_default_pager_filename_t name,
	boolean_t add
);

#endif	/* not defined(_default_pager_user_) */
