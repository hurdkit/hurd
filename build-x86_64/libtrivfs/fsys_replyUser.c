#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include "fsys_reply_U.h"
#define EXPORT_BOOLEAN
#include <mach/boolean.h>
#include <mach/kern_return.h>
#include <mach/message.h>
#include <mach/notify.h>
#include <mach/mach_types.h>
#include <mach/mig_errors.h>
#include <mach/mig_support.h>
#include <stdint.h>

#ifndef	mig_internal
#define	mig_internal	static
#endif

#ifndef	mig_external
#define mig_external
#endif

#ifndef	mig_unlikely
#define	mig_unlikely(X)	__builtin_expect (!! (X), 0)
#endif

#ifndef	TypeCheck
#define	TypeCheck 1
#endif

#ifndef	UseExternRCSId
#define	UseExternRCSId		1
#endif

#define BAD_TYPECHECK(type, check) mig_unlikely (({\
  union { mach_msg_type_t t; uint64_t w; } _t, _c;\
  _t.t = *(type); _c.t = *(check);_t.w != _c.w; }))
#define msgh_request_port	msgh_remote_port
#define msgh_reply_port		msgh_local_port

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
mig_external kern_return_t fsys_startup_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code,
	mach_port_t realnode,
	mach_msg_type_name_t realnodePoly
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
		mach_msg_type_t realnodeType;
		mach_port_name_inlined_t realnode;
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;

	boolean_t msgh_simple = TRUE;

	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	const mach_msg_type_t realnodeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	if (MACH_MSG_TYPE_PORT_ANY(reply_portPoly))
		msgh_simple = FALSE;

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->realnodeType = realnodeType;

	InP->realnode.name = realnode;

	if (MACH_MSG_TYPE_PORT_ANY(realnodePoly))
		msgh_simple = FALSE;

	InP->realnodeType.msgt_name = realnodePoly;

	InP->Head.msgh_bits = msgh_simple ?
		MACH_MSGH_BITS(reply_portPoly, 0) :
		(MACH_MSGH_BITS_COMPLEX|
		 MACH_MSGH_BITS(reply_portPoly, 0));
	/* msgh_size filled below */
	InP->Head.msgh_request_port = reply_port;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22100;

	_Static_assert(sizeof(Request) == 64, "Request expected to be 64 bytes");
	InP->Head.msgh_size = 64;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, 64, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_goaway_reply */
mig_external kern_return_t fsys_goaway_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;


	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->Head.msgh_bits =
		MACH_MSGH_BITS(reply_portPoly, 0);
	/* msgh_size filled below */
	InP->Head.msgh_request_port = reply_port;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22101;

	_Static_assert(sizeof(Request) == 48, "Request expected to be 48 bytes");
	InP->Head.msgh_size = 48;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, 48, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_getroot_reply */
mig_external kern_return_t fsys_getroot_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code,
	retry_type do_retry,
	const_string_t retry_name,
	mach_port_t file,
	mach_msg_type_name_t filePoly
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
		mach_msg_type_t do_retryType;
		retry_type do_retry;
		char do_retryPad[4];
		mach_msg_type_t retry_nameType;
		string_t retry_name;
		mach_msg_type_t fileType;
		mach_port_name_inlined_t file;
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;

	boolean_t msgh_simple = TRUE;

	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	const mach_msg_type_t do_retryType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(retry_type) == 4 * 1, "expected retry_type to be size 4 * 1");

	const mach_msg_type_t retry_nameType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(string_t) == 1 * 1024, "expected string_t to be size 1 * 1024");

	const mach_msg_type_t fileType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	if (MACH_MSG_TYPE_PORT_ANY(reply_portPoly))
		msgh_simple = FALSE;

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->do_retryType = do_retryType;

	InP->do_retry = do_retry;

	InP->retry_nameType = retry_nameType;

	(void) __mig_strncpy(InP->retry_name, retry_name, 1024);

	InP->fileType = fileType;

	InP->file.name = file;

	if (MACH_MSG_TYPE_PORT_ANY(filePoly))
		msgh_simple = FALSE;

	InP->fileType.msgt_name = filePoly;

	InP->Head.msgh_bits = msgh_simple ?
		MACH_MSGH_BITS(reply_portPoly, 0) :
		(MACH_MSGH_BITS_COMPLEX|
		 MACH_MSGH_BITS(reply_portPoly, 0));
	/* msgh_size filled below */
	InP->Head.msgh_request_port = reply_port;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22102;

	_Static_assert(sizeof(Request) == 1112, "Request expected to be 1112 bytes");
	InP->Head.msgh_size = 1112;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, 1112, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_getfile_reply */
mig_external kern_return_t fsys_getfile_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code,
	mach_port_t file,
	mach_msg_type_name_t filePoly
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
		mach_msg_type_t fileType;
		mach_port_name_inlined_t file;
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;

	boolean_t msgh_simple = TRUE;

	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	const mach_msg_type_t fileType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	if (MACH_MSG_TYPE_PORT_ANY(reply_portPoly))
		msgh_simple = FALSE;

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->fileType = fileType;

	InP->file.name = file;

	if (MACH_MSG_TYPE_PORT_ANY(filePoly))
		msgh_simple = FALSE;

	InP->fileType.msgt_name = filePoly;

	InP->Head.msgh_bits = msgh_simple ?
		MACH_MSGH_BITS(reply_portPoly, 0) :
		(MACH_MSGH_BITS_COMPLEX|
		 MACH_MSGH_BITS(reply_portPoly, 0));
	/* msgh_size filled below */
	InP->Head.msgh_request_port = reply_port;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22103;

	_Static_assert(sizeof(Request) == 64, "Request expected to be 64 bytes");
	InP->Head.msgh_size = 64;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, 64, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_syncfs_reply */
mig_external kern_return_t fsys_syncfs_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;


	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->Head.msgh_bits =
		MACH_MSGH_BITS(reply_portPoly, 0);
	/* msgh_size filled below */
	InP->Head.msgh_request_port = reply_port;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22104;

	_Static_assert(sizeof(Request) == 48, "Request expected to be 48 bytes");
	InP->Head.msgh_size = 48;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, 48, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_set_options_reply */
mig_external kern_return_t fsys_set_options_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;


	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->Head.msgh_bits =
		MACH_MSGH_BITS(reply_portPoly, 0);
	/* msgh_size filled below */
	InP->Head.msgh_request_port = reply_port;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22105;

	_Static_assert(sizeof(Request) == 48, "Request expected to be 48 bytes");
	InP->Head.msgh_size = 48;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, 48, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_getpriv_reply */
mig_external kern_return_t fsys_getpriv_reply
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
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
		mach_msg_type_t host_privType;
		mach_port_name_inlined_t host_priv;
		mach_msg_type_t device_masterType;
		mach_port_name_inlined_t device_master;
		mach_msg_type_t fstaskType;
		mach_port_name_inlined_t fstask;
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;

	boolean_t msgh_simple = TRUE;

	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	const mach_msg_type_t host_privType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	const mach_msg_type_t device_masterType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	const mach_msg_type_t fstaskType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	if (MACH_MSG_TYPE_PORT_ANY(reply_port_Poly))
		msgh_simple = FALSE;

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->host_privType = host_privType;

	InP->host_priv.name = host_priv;

	if (MACH_MSG_TYPE_PORT_ANY(host_privPoly))
		msgh_simple = FALSE;

	InP->host_privType.msgt_name = host_privPoly;

	InP->device_masterType = device_masterType;

	InP->device_master.name = device_master;

	if (MACH_MSG_TYPE_PORT_ANY(device_masterPoly))
		msgh_simple = FALSE;

	InP->device_masterType.msgt_name = device_masterPoly;

	InP->fstaskType = fstaskType;

	InP->fstask.name = fstask;

	if (MACH_MSG_TYPE_PORT_ANY(fstaskPoly))
		msgh_simple = FALSE;

	InP->fstaskType.msgt_name = fstaskPoly;

	InP->Head.msgh_bits = msgh_simple ?
		MACH_MSGH_BITS(reply_port_Poly, 0) :
		(MACH_MSGH_BITS_COMPLEX|
		 MACH_MSGH_BITS(reply_port_Poly, 0));
	/* msgh_size filled below */
	InP->Head.msgh_request_port = reply_port_;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22106;

	_Static_assert(sizeof(Request) == 96, "Request expected to be 96 bytes");
	InP->Head.msgh_size = 96;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, 96, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_init_reply */
mig_external kern_return_t fsys_init_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;


	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->Head.msgh_bits =
		MACH_MSGH_BITS(reply_portPoly, 0);
	/* msgh_size filled below */
	InP->Head.msgh_request_port = reply_port;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22107;

	_Static_assert(sizeof(Request) == 48, "Request expected to be 48 bytes");
	InP->Head.msgh_size = 48;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, 48, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_forward_reply */
mig_external kern_return_t fsys_forward_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;


	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->Head.msgh_bits =
		MACH_MSGH_BITS(reply_portPoly, 0);
	/* msgh_size filled below */
	InP->Head.msgh_request_port = reply_port;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22108;

	_Static_assert(sizeof(Request) == 48, "Request expected to be 48 bytes");
	InP->Head.msgh_size = 48;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, 48, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_get_options_reply */
mig_external kern_return_t fsys_get_options_reply
(
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	kern_return_t return_code,
	const_data_t options,
	mach_msg_type_number_t optionsCnt
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
		mach_msg_type_long_t optionsType;
		union {
			char options[2048];
			const char *optionsP;
		};
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;

	boolean_t msgh_simple = TRUE;
	unsigned int msgh_size;

	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	const mach_msg_type_long_t optionsType = {
		.msgtl_header = {
			.msgt_name =		(unsigned char) MACH_MSG_TYPE_CHAR,
			.msgt_size =		8,
			.msgt_number =		2048,
			.msgt_inline =		TRUE,
			.msgt_longform =		TRUE,
			.msgt_deallocate =		FALSE,
			.msgt_unused =		0
		},
	};

	if (MACH_MSG_TYPE_PORT_ANY(reply_portPoly))
		msgh_simple = FALSE;

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->optionsType = optionsType;

	if (optionsCnt > 2048) {
		InP->optionsType.msgtl_header.msgt_inline = FALSE;
		InP->optionsP = options;
		msgh_simple = FALSE;
	}
	else if (optionsCnt) {
		memcpy(InP->options, options, optionsCnt);
	}

	InP->optionsType.msgtl_number = optionsCnt;

	msgh_size = 56 + ((InP->optionsType.msgtl_header.msgt_inline) ? (optionsCnt + 7) & ~7 : sizeof(char *));
	InP->Head.msgh_bits = msgh_simple ?
		MACH_MSGH_BITS(reply_portPoly, 0) :
		(MACH_MSGH_BITS_COMPLEX|
		 MACH_MSGH_BITS(reply_portPoly, 0));
	/* msgh_size filled below */
	InP->Head.msgh_request_port = reply_port;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22109;

	InP->Head.msgh_size = msgh_size;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, msgh_size, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_get_children_reply */
mig_external kern_return_t fsys_get_children_reply
(
	fsys_t server,
	kern_return_t return_code,
	const_data_t children,
	mach_msg_type_number_t childrenCnt
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
		mach_msg_type_long_t childrenType;
		union {
			char children[2048];
			const char *childrenP;
		};
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;

	boolean_t msgh_simple = TRUE;
	unsigned int msgh_size;

	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	const mach_msg_type_long_t childrenType = {
		.msgtl_header = {
			.msgt_name =		(unsigned char) MACH_MSG_TYPE_CHAR,
			.msgt_size =		8,
			.msgt_number =		2048,
			.msgt_inline =		TRUE,
			.msgt_longform =		TRUE,
			.msgt_deallocate =		FALSE,
			.msgt_unused =		0
		},
	};

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->childrenType = childrenType;

	if (childrenCnt > 2048) {
		InP->childrenType.msgtl_header.msgt_inline = FALSE;
		InP->childrenP = children;
		msgh_simple = FALSE;
	}
	else if (childrenCnt) {
		memcpy(InP->children, children, childrenCnt);
	}

	InP->childrenType.msgtl_number = childrenCnt;

	msgh_size = 56 + ((InP->childrenType.msgtl_header.msgt_inline) ? (childrenCnt + 7) & ~7 : sizeof(char *));
	InP->Head.msgh_bits = msgh_simple ?
		MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) :
		(MACH_MSGH_BITS_COMPLEX|
		 MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0));
	/* msgh_size filled below */
	InP->Head.msgh_request_port = server;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22110;

	InP->Head.msgh_size = msgh_size;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, msgh_size, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

/* SimpleRoutine fsys_get_source_reply */
mig_external kern_return_t fsys_get_source_reply
(
	fsys_t server,
	kern_return_t return_code,
	const_string_t source
)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t return_codeType;
		kern_return_t return_code;
		char return_codePad[4];
		mach_msg_type_t sourceType;
		string_t source;
	} Request;

	union {
		Request In;
	} Mess;

	Request *InP = &Mess.In;


	const mach_msg_type_t return_codeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	const mach_msg_type_t sourceType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(string_t) == 1 * 1024, "expected string_t to be size 1 * 1024");

	InP->return_codeType = return_codeType;

	InP->return_code = return_code;

	InP->sourceType = sourceType;

	(void) __mig_strncpy(InP->source, source, 1024);

	InP->Head.msgh_bits =
		MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	/* msgh_size filled below */
	InP->Head.msgh_request_port = server;
	InP->Head.msgh_reply_port = MACH_PORT_NULL;
	InP->Head.msgh_seqno = 0;
	InP->Head.msgh_id = 22111;

	_Static_assert(sizeof(Request) == 1080, "Request expected to be 1080 bytes");
	InP->Head.msgh_size = 1080;

	return __mach_msg(&InP->Head, MACH_SEND_MSG|MACH_MSG_OPTION_NONE, 1080, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}
