#ifndef	_acpi_user_
#define	_acpi_user_

/* Module acpi */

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

/* Routine acpi_sleep */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t acpi_sleep
(
	acpi_t master,
	int sleep_state
);

/* Routine acpi_get_pci_irq */
#ifdef	mig_external
mig_external
#else
extern
#endif
kern_return_t acpi_get_pci_irq
(
	acpi_t master,
	int bus,
	int dev,
	int func,
	int *irq
);

#endif	/* not defined(_acpi_user_) */
