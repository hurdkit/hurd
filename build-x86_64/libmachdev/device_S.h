#ifndef	_device_server_
#define	_device_server_

/* Module device */

#include <mach/kern_return.h>
#include <mach/port.h>
#include <mach/message.h>

#include <mach/mig_errors.h>
#include <mach/std_types.h>
#include <mach/mach_types.h>
#include "libmachdev/mig-decls.h"
#include <device/device_types.h>
#include <device/net_status.h>

/* Routine device_open */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_open
(
	mach_port_t master_port,
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	dev_mode_t mode,
	const_dev_name_t name,
	mach_port_t *device,
	mach_msg_type_name_t *devicePoly
);

/* Routine device_close */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_close
(
	mach_device_t device
);

/* Routine device_write */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_write
(
	mach_device_t device,
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	dev_mode_t mode,
	recnum_t recnum,
	io_buf_ptr_t data,
	mach_msg_type_number_t dataCnt,
	int *bytes_written
);

/* Routine device_write_inband */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_write_inband
(
	mach_device_t device,
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	dev_mode_t mode,
	recnum_t recnum,
	const io_buf_ptr_inband_t data,
	mach_msg_type_number_t dataCnt,
	int *bytes_written
);

/* Routine device_read */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_read
(
	mach_device_t device,
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	dev_mode_t mode,
	recnum_t recnum,
	int bytes_wanted,
	io_buf_ptr_t *data,
	mach_msg_type_number_t *dataCnt
);

/* Routine device_read_inband */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_read_inband
(
	mach_device_t device,
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	dev_mode_t mode,
	recnum_t recnum,
	int bytes_wanted,
	io_buf_ptr_inband_t data,
	mach_msg_type_number_t *dataCnt
);

/* Routine device_open_new */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_open_new
(
	mach_port_t master_port,
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	dev_mode_t mode,
	const_dev_name_t name,
	mach_port_t *device,
	mach_msg_type_name_t *devicePoly
);

/* Routine device_map */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_map
(
	mach_device_t device,
	vm_prot_t prot,
	vm_offset_t offset,
	vm_size_t size,
	mach_port_t *pager,
	int unmap
);

/* Routine device_set_status */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_set_status
(
	mach_device_t device,
	dev_flavor_t flavor,
	const dev_status_t status,
	mach_msg_type_number_t statusCnt
);

/* Routine device_get_status */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_get_status
(
	mach_device_t device,
	dev_flavor_t flavor,
	dev_status_t status,
	mach_msg_type_number_t *statusCnt
);

/* Routine device_set_filter */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_set_filter
(
	mach_device_t device,
	mach_port_t receive_port,
	int priority,
	const filter_array_t filter,
	mach_msg_type_number_t filterCnt
);

/* Routine device_intr_register */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_intr_register
(
	mach_device_t device,
	int id,
	int flags,
	mach_port_t receive_port
);

/* Routine device_intr_ack */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t ds_device_intr_ack
(
	mach_device_t device,
	mach_port_t receive_port
);

extern mig_routine_t device_server_routines[];
static __inline mig_routine_t device_server_routine
	(const mach_msg_header_t *InHeadP)
{
	int msgh_id;

	msgh_id = InHeadP->msgh_id - 2800;

	if ((msgh_id > 14) || (msgh_id < 0))
		return 0;

	return device_server_routines[msgh_id];
}

#endif	/* not defined(_device_server_) */
