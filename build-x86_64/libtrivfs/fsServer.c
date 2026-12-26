/* Module fs */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#define EXPORT_BOOLEAN
#include <mach/boolean.h>
#include <mach/kern_return.h>
#include <mach/message.h>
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
#define msgh_request_port	msgh_local_port
#define MACH_MSGH_BITS_REQUEST(bits)	MACH_MSGH_BITS_LOCAL(bits)
#define msgh_reply_port		msgh_remote_port
#define MACH_MSGH_BITS_REPLY(bits)	MACH_MSGH_BITS_REMOTE(bits)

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
#include "libtrivfs/mig-decls.h"

/* Routine file_exec */
mig_internal void _Xfile_exec
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t exec_taskType;
		mach_port_name_inlined_t exec_task;
		mach_msg_type_t flagsType;
		int flags;
		char flagsPad[4];
		mach_msg_type_long_t argvType;
		union {
			char argv[2048];
			char *argvP;
		};
		mach_msg_type_long_t envpType;
		union {
			char envp[2048];
			char *envpP;
		};
		mach_msg_type_long_t fdarrayType;
		union {
			mach_port_name_inlined_t fdarray[256];
			mach_port_t *fdarrayP;
		};
		mach_msg_type_long_t portarrayType;
		union {
			mach_port_name_inlined_t portarray[256];
			mach_port_t *portarrayP;
		};
		mach_msg_type_long_t intarrayType;
		union {
			int intarray[512];
			int *intarrayP;
		};
		mach_msg_type_long_t deallocnamesType;
		union {
			mach_port_name_t deallocnames[512];
			mach_port_name_t *deallocnamesP;
		};
		mach_msg_type_long_t destroynamesType;
		union {
			mach_port_name_t destroynames[512];
			mach_port_name_t *destroynamesP;
		};
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Request *In1P;
	Request *In2P;
	Request *In3P;
	Request *In4P;
	Request *In5P;
	Request *In6P;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_exec
		(trivfs_protid_t exec_file, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t exec_task, int flags, const_data_t argv, mach_msg_type_number_t argvCnt, const_data_t envp, mach_msg_type_number_t envpCnt, const_portarray_t fdarray, mach_msg_type_number_t fdarrayCnt, const_portarray_t portarray, mach_msg_type_number_t portarrayCnt, const_intarray_t intarray, mach_msg_type_number_t intarrayCnt, const_mach_port_name_array_t deallocnames, mach_msg_type_number_t deallocnamesCnt, const_mach_port_name_array_t destroynames, mach_msg_type_number_t destroynamesCnt);

	unsigned int msgh_size;
	unsigned int msgh_size_delta;

	const mach_msg_type_t exec_taskCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t flagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t exec_file;
	mach_port_t reply;

	mach_port_t *fdarrayP;
	mach_port_t *portarrayP;

#if	TypeCheck
	msgh_size = In0P->Head.msgh_size;
	if (mig_unlikely ((msgh_size < 120) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->exec_taskType, &exec_taskCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->flagsType, &flagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely ((In0P->argvType.msgtl_header.msgt_longform != TRUE) ||
	    (In0P->argvType.msgtl_name != MACH_MSG_TYPE_CHAR) ||
	    (In0P->argvType.msgtl_size != 8)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In0P->argvType.msgtl_header.msgt_inline) ? (In0P->argvType.msgtl_number + 7) & ~7 : sizeof(char *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 120 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In1P = (Request *) ((char *) In0P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In1P->envpType.msgtl_header.msgt_longform != TRUE) ||
	    (In1P->envpType.msgtl_name != MACH_MSG_TYPE_CHAR) ||
	    (In1P->envpType.msgtl_size != 8)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In1P->envpType.msgtl_header.msgt_inline) ? (In1P->envpType.msgtl_number + 7) & ~7 : sizeof(char *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 120 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In2P = (Request *) ((char *) In1P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In2P->fdarrayType.msgtl_header.msgt_longform != TRUE) ||
	    (In2P->fdarrayType.msgtl_name != MACH_MSG_TYPE_PORT_SEND) ||
	    (In2P->fdarrayType.msgtl_size != 64 && In2P->fdarrayType.msgtl_header.msgt_inline == TRUE) || 
	    (In2P->fdarrayType.msgtl_size != 32 && In2P->fdarrayType.msgtl_header.msgt_inline == FALSE)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In2P->fdarrayType.msgtl_header.msgt_inline) ? 8 * In2P->fdarrayType.msgtl_number : sizeof(mach_port_t *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 120 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In3P = (Request *) ((char *) In2P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In3P->portarrayType.msgtl_header.msgt_longform != TRUE) ||
	    (In3P->portarrayType.msgtl_name != MACH_MSG_TYPE_PORT_SEND) ||
	    (In3P->portarrayType.msgtl_size != 64 && In3P->portarrayType.msgtl_header.msgt_inline == TRUE) || 
	    (In3P->portarrayType.msgtl_size != 32 && In3P->portarrayType.msgtl_header.msgt_inline == FALSE)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In3P->portarrayType.msgtl_header.msgt_inline) ? 8 * In3P->portarrayType.msgtl_number : sizeof(mach_port_t *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 120 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In4P = (Request *) ((char *) In3P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In4P->intarrayType.msgtl_header.msgt_longform != TRUE) ||
	    (In4P->intarrayType.msgtl_name != MACH_MSG_TYPE_INTEGER_32) ||
	    (In4P->intarrayType.msgtl_size != 32)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In4P->intarrayType.msgtl_header.msgt_inline) ? (4 * In4P->intarrayType.msgtl_number + 7) & ~7 : sizeof(int *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 120 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In5P = (Request *) ((char *) In4P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In5P->deallocnamesType.msgtl_header.msgt_longform != TRUE) ||
	    (In5P->deallocnamesType.msgtl_name != MACH_MSG_TYPE_PORT_NAME) ||
	    (In5P->deallocnamesType.msgtl_size != 32)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In5P->deallocnamesType.msgtl_header.msgt_inline) ? (4 * In5P->deallocnamesType.msgtl_number + 7) & ~7 : sizeof(mach_port_name_t *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 120 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In6P = (Request *) ((char *) In5P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In6P->destroynamesType.msgtl_header.msgt_longform != TRUE) ||
	    (In6P->destroynamesType.msgtl_name != MACH_MSG_TYPE_PORT_NAME) ||
	    (In6P->destroynamesType.msgtl_size != 32)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely (msgh_size != 120 + ((In6P->destroynamesType.msgtl_header.msgt_inline) ? (4 * In6P->destroynamesType.msgtl_number + 7) & ~7 : sizeof(mach_port_name_t *))))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		exec_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		exec_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	if (In2P->fdarrayType.msgtl_header.msgt_inline) {
		fdarrayP = (mach_port_t *)In2P->fdarray;
		mach_msg_type_number_t i;
		/* Resizes the mach_port_name_inlined_t input array as an array of mach_port_name_t. */
		for (i = 1; i < In2P->fdarrayType.msgtl_number; i++) {
			fdarrayP[i] = In2P->fdarray[i].name;
		}
	} else {
		fdarrayP = In2P->fdarrayP;
	}
	if (In3P->portarrayType.msgtl_header.msgt_inline) {
		portarrayP = (mach_port_t *)In3P->portarray;
		mach_msg_type_number_t i;
		/* Resizes the mach_port_name_inlined_t input array as an array of mach_port_name_t. */
		for (i = 1; i < In3P->portarrayType.msgtl_number; i++) {
			portarrayP[i] = In3P->portarray[i].name;
		}
	} else {
		portarrayP = In3P->portarrayP;
	}
	OutP->RetCode = trivfs_S_file_exec(exec_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->exec_task.name, In0P->flags, (In0P->argvType.msgtl_header.msgt_inline) ? In0P->argv : In0P->argvP, In0P->argvType.msgtl_number, (In1P->envpType.msgtl_header.msgt_inline) ? In1P->envp : In1P->envpP, In1P->envpType.msgtl_number, fdarrayP, In2P->fdarrayType.msgtl_number, portarrayP, In3P->portarrayType.msgtl_number, (In4P->intarrayType.msgtl_header.msgt_inline) ? In4P->intarray : In4P->intarrayP, In4P->intarrayType.msgtl_number, (In5P->deallocnamesType.msgtl_header.msgt_inline) ? In5P->deallocnames : In5P->deallocnamesP, In5P->deallocnamesType.msgtl_number, (In6P->destroynamesType.msgtl_header.msgt_inline) ? In6P->destroynames : In6P->destroynamesP, In6P->destroynamesType.msgtl_number);
	if (OutP->RetCode != KERN_SUCCESS && In3P->portarrayType.msgtl_header.msgt_inline) {
		mach_msg_type_number_t i;
		/* Restore the mach_port_name_inlined_t input array for message destruction. */
		for (i = In3P->portarrayType.msgtl_number; i > 1; i--) {
			In3P->portarray[i-1].name = portarrayP[i-1];
		}
	}
	if (OutP->RetCode != KERN_SUCCESS && In2P->fdarrayType.msgtl_header.msgt_inline) {
		mach_msg_type_number_t i;
		/* Restore the mach_port_name_inlined_t input array for message destruction. */
		for (i = In2P->fdarrayType.msgtl_number; i > 1; i--) {
			In2P->fdarray[i-1].name = fdarrayP[i-1];
		}
	}
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In6P->destroynamesType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In6P->destroynamesP, 4 *  In6P->destroynamesType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In5P->deallocnamesType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In5P->deallocnamesP, 4 *  In5P->deallocnamesType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In4P->intarrayType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In4P->intarrayP, 4 *  In4P->intarrayType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In3P->portarrayType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In3P->portarrayP, 4 *  In3P->portarrayType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In2P->fdarrayType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In2P->fdarrayP, 4 *  In2P->fdarrayType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In1P->envpType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In1P->envpP,  In1P->envpType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In0P->argvType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In0P->argvP,  In0P->argvType.msgtl_number);
	trivfs_end_using_protid(exec_file);
}

/* Default implementation of trivfs_S_file_exec */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_exec
(
	trivfs_protid_t exec_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t exec_task,
	int flags,
	const_data_t argv,
	mach_msg_type_number_t argvCnt,
	const_data_t envp,
	mach_msg_type_number_t envpCnt,
	const_portarray_t fdarray,
	mach_msg_type_number_t fdarrayCnt,
	const_portarray_t portarray,
	mach_msg_type_number_t portarrayCnt,
	const_intarray_t intarray,
	mach_msg_type_number_t intarrayCnt,
	const_mach_port_name_array_t deallocnames,
	mach_msg_type_number_t deallocnamesCnt,
	const_mach_port_name_array_t destroynames,
	mach_msg_type_number_t destroynamesCnt
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_chown */
mig_internal void _Xfile_chown
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t new_ownerType;
		uid_t new_owner;
		char new_ownerPad[4];
		mach_msg_type_t new_groupType;
		gid_t new_group;
		char new_groupPad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_chown
		(trivfs_protid_t chown_file, mach_port_t reply, mach_msg_type_name_t replyPoly, uid_t new_owner, gid_t new_group);

	const mach_msg_type_t new_ownerCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t new_groupCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t chown_file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 64) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->new_ownerType, &new_ownerCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->new_groupType, &new_groupCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		chown_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		chown_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_chown(chown_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->new_owner, In0P->new_group);
	trivfs_end_using_protid(chown_file);
}

/* Default implementation of trivfs_S_file_chown */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_chown
(
	trivfs_protid_t chown_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	uid_t new_owner,
	gid_t new_group
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_chauthor */
mig_internal void _Xfile_chauthor
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t new_authorType;
		uid_t new_author;
		char new_authorPad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_chauthor
		(trivfs_protid_t chauth_file, mach_port_t reply, mach_msg_type_name_t replyPoly, uid_t new_author);

	const mach_msg_type_t new_authorCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t chauth_file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 48) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->new_authorType, &new_authorCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		chauth_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		chauth_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_chauthor(chauth_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->new_author);
	trivfs_end_using_protid(chauth_file);
}

/* Default implementation of trivfs_S_file_chauthor */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_chauthor
(
	trivfs_protid_t chauth_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	uid_t new_author
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_chmod */
mig_internal void _Xfile_chmod
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t new_modeType;
		mode_t new_mode;
		char new_modePad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_chmod
		(trivfs_protid_t chmod_file, mach_port_t reply, mach_msg_type_name_t replyPoly, mode_t new_mode);

	const mach_msg_type_t new_modeCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t chmod_file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 48) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->new_modeType, &new_modeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		chmod_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		chmod_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_chmod(chmod_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->new_mode);
	trivfs_end_using_protid(chmod_file);
}

/* Default implementation of trivfs_S_file_chmod */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_chmod
(
	trivfs_protid_t chmod_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mode_t new_mode
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_chflags */
mig_internal void _Xfile_chflags
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t new_flagsType;
		int new_flags;
		char new_flagsPad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_chflags
		(trivfs_protid_t chflags_file, mach_port_t reply, mach_msg_type_name_t replyPoly, int new_flags);

	const mach_msg_type_t new_flagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t chflags_file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 48) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->new_flagsType, &new_flagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		chflags_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		chflags_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_chflags(chflags_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->new_flags);
	trivfs_end_using_protid(chflags_file);
}

/* Default implementation of trivfs_S_file_chflags */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_chflags
(
	trivfs_protid_t chflags_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int new_flags
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_utimes */
mig_internal void _Xfile_utimes
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t new_atimeType;
		time_value_t new_atime;
		mach_msg_type_t new_mtimeType;
		time_value_t new_mtime;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_utimes
		(trivfs_protid_t utimes_file, mach_port_t reply, mach_msg_type_name_t replyPoly, time_value_t new_atime, time_value_t new_mtime);

	const mach_msg_type_t new_atimeCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_64,
		.msgt_size =		64,
		.msgt_number =		2,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t new_mtimeCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_64,
		.msgt_size =		64,
		.msgt_number =		2,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t utimes_file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 80) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->new_atimeType, &new_atimeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->new_mtimeType, &new_mtimeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		utimes_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		utimes_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_utimes(utimes_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->new_atime, In0P->new_mtime);
	trivfs_end_using_protid(utimes_file);
}

/* Default implementation of trivfs_S_file_utimes */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_utimes
(
	trivfs_protid_t utimes_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	time_value_t new_atime,
	time_value_t new_mtime
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_set_size */
mig_internal void _Xfile_set_size
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t new_sizeType;
		loff_t new_size;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_set_size
		(trivfs_protid_t trunc_file, mach_port_t reply, mach_msg_type_name_t replyPoly, loff_t new_size);

	const mach_msg_type_t new_sizeCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_64,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t trunc_file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 48) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->new_sizeType, &new_sizeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		trunc_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		trunc_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_set_size(trunc_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->new_size);
	trivfs_end_using_protid(trunc_file);
}

/* Default implementation of trivfs_S_file_set_size */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_set_size
(
	trivfs_protid_t trunc_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	loff_t new_size
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_lock */
mig_internal void _Xfile_lock
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t flagsType;
		int flags;
		char flagsPad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_lock
		(trivfs_protid_t lock_file, mach_port_t reply, mach_msg_type_name_t replyPoly, int flags);

	const mach_msg_type_t flagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t lock_file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 48) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->flagsType, &flagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		lock_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		lock_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_lock(lock_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->flags);
	trivfs_end_using_protid(lock_file);
}

/* Default implementation of trivfs_S_file_lock */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_lock
(
	trivfs_protid_t lock_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int flags
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_lock_stat */
mig_internal void _Xfile_lock_stat
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t mystatusType;
		int mystatus;
		char mystatusPad[4];
		mach_msg_type_t otherstatusType;
		int otherstatus;
		char otherstatusPad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_lock_stat
		(trivfs_protid_t lock_file, mach_port_t reply, mach_msg_type_name_t replyPoly, int *mystatus, int *otherstatus);

	const mach_msg_type_t mystatusType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(int) == 4 * 1, "expected int to be size 4 * 1");

	const mach_msg_type_t otherstatusType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(int) == 4 * 1, "expected int to be size 4 * 1");

	trivfs_protid_t lock_file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		lock_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		lock_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_lock_stat(lock_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &OutP->mystatus, &OutP->otherstatus);
	trivfs_end_using_protid(lock_file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	OutP->Head.msgh_size = 80;

	OutP->mystatusType = mystatusType;

	OutP->otherstatusType = otherstatusType;
}

/* Default implementation of trivfs_S_file_lock_stat */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_lock_stat
(
	trivfs_protid_t lock_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int *mystatus,
	int *otherstatus
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_check_access */
mig_internal void _Xfile_check_access
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t allowedType;
		int allowed;
		char allowedPad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_check_access
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, int *allowed);

	const mach_msg_type_t allowedType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(int) == 4 * 1, "expected int to be size 4 * 1");

	trivfs_protid_t file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_check_access(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &OutP->allowed);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	OutP->Head.msgh_size = 64;

	OutP->allowedType = allowedType;
}

/* Default implementation of trivfs_S_file_check_access */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_check_access
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int *allowed
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_notice_changes */
mig_internal void _Xfile_notice_changes
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t portType;
		mach_port_name_inlined_t port;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_notice_changes
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t port);

	const mach_msg_type_t portCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 48) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->portType, &portCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_notice_changes(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->port.name);
	trivfs_end_using_protid(file);
}

/* Default implementation of trivfs_S_file_notice_changes */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_notice_changes
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t port
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_getcontrol */
mig_internal void _Xfile_getcontrol
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t controlType;
		mach_port_name_inlined_t control;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_getcontrol
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t *control, mach_msg_type_name_t *controlPoly);

	boolean_t msgh_simple = msgh_simple;
	const mach_msg_type_t controlType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	trivfs_protid_t file;
	mach_port_t reply;
	mach_msg_type_name_t controlPoly;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_getcontrol(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &OutP->control.name, &controlPoly);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;
	OutP->Head.msgh_size = 64;

	OutP->controlType = controlType;

	if (MACH_MSG_TYPE_PORT_ANY(controlPoly))
		msgh_simple = FALSE;

	OutP->controlType.msgt_name = controlPoly;

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_file_getcontrol */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_getcontrol
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t *control,
	mach_msg_type_name_t *controlPoly
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_statfs */
mig_internal void _Xfile_statfs
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t infoType;
		fsys_statfsbuf_t info;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_statfs
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, fsys_statfsbuf_t *info);

	const mach_msg_type_t infoType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_64,
		.msgt_size =		64,
		.msgt_number =		14,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(fsys_statfsbuf_t) == 8 * 14, "expected fsys_statfsbuf_t to be size 8 * 14");

	trivfs_protid_t file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_statfs(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &OutP->info);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	OutP->Head.msgh_size = 168;

	OutP->infoType = infoType;
}

/* Default implementation of trivfs_S_file_statfs */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_statfs
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	fsys_statfsbuf_t *info
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_sync */
mig_internal void _Xfile_sync
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t waitType;
		int wait;
		char waitPad[4];
		mach_msg_type_t omit_metadataType;
		int omit_metadata;
		char omit_metadataPad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_sync
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, int wait, int omit_metadata);

	const mach_msg_type_t waitCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t omit_metadataCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 64) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->waitType, &waitCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->omit_metadataType, &omit_metadataCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_sync(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->wait, In0P->omit_metadata);
	trivfs_end_using_protid(file);
}

/* Default implementation of trivfs_S_file_sync */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_sync
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int wait,
	int omit_metadata
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_syncfs */
mig_internal void _Xfile_syncfs
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t waitType;
		int wait;
		char waitPad[4];
		mach_msg_type_t do_childrenType;
		int do_children;
		char do_childrenPad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_syncfs
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, int wait, int do_children);

	const mach_msg_type_t waitCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t do_childrenCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 64) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->waitType, &waitCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->do_childrenType, &do_childrenCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_syncfs(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->wait, In0P->do_children);
	trivfs_end_using_protid(file);
}

/* Default implementation of trivfs_S_file_syncfs */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_syncfs
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int wait,
	int do_children
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_get_storage_info */
mig_internal void _Xfile_get_storage_info
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_long_t portsType;
		union {
			mach_port_name_inlined_t ports[256];
			mach_port_t *portsP;
		};
		mach_msg_type_long_t intsType;
		union {
			int ints[512];
			int *intsP;
		};
		mach_msg_type_long_t offsetsType;
		union {
			loff_t offsets[256];
			loff_t *offsetsP;
		};
		mach_msg_type_long_t dataType;
		union {
			char data[2048];
			char *dataP;
		};
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_get_storage_info
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, portarray_t *ports, mach_msg_type_name_t *portsPoly, mach_msg_type_number_t *portsCnt, intarray_t *ints, mach_msg_type_number_t *intsCnt, off_array_t *offsets, mach_msg_type_number_t *offsetsCnt, data_t *data, mach_msg_type_number_t *dataCnt);

	boolean_t msgh_simple = msgh_simple;
	unsigned int msgh_size;
	unsigned int msgh_size_delta;

	const mach_msg_type_long_t portsType = {
		.msgtl_header = {
			.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
			.msgt_size =		64,
			.msgt_number =		256,
			.msgt_inline =		TRUE,
			.msgt_longform =		TRUE,
			.msgt_deallocate =		FALSE,
			.msgt_unused =		0
		},
	};

	const mach_msg_type_long_t intsType = {
		.msgtl_header = {
			.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
			.msgt_size =		32,
			.msgt_number =		512,
			.msgt_inline =		TRUE,
			.msgt_longform =		TRUE,
			.msgt_deallocate =		FALSE,
			.msgt_unused =		0
		},
	};

	const mach_msg_type_long_t offsetsType = {
		.msgtl_header = {
			.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_64,
			.msgt_size =		64,
			.msgt_number =		256,
			.msgt_inline =		TRUE,
			.msgt_longform =		TRUE,
			.msgt_deallocate =		FALSE,
			.msgt_unused =		0
		},
	};

	const mach_msg_type_long_t dataType = {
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

	trivfs_protid_t file;
	mach_port_t reply;
	mach_msg_type_name_t portsPoly;
	mach_msg_type_number_t portsCnt;
	int ints[512];
	mach_msg_type_number_t intsCnt;
	loff_t offsets[256];
	mach_msg_type_number_t offsetsCnt;
	char data[2048];
	mach_msg_type_number_t dataCnt;

	mach_port_t *portsP;
	int *intsP;
	loff_t *offsetsP;
	char *dataP;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	portsP = (mach_port_t *)OutP->ports;
	portsCnt = 256;

	intsP = ints;
	intsCnt = 512;

	offsetsP = offsets;
	offsetsCnt = 256;

	dataP = data;
	dataCnt = 2048;

	OutP->RetCode = trivfs_S_file_get_storage_info(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &portsP, &portsPoly, &portsCnt, &intsP, &intsCnt, &offsetsP, &offsetsCnt, &dataP, &dataCnt);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;

	OutP->portsType = portsType;
	if (portsP != (mach_port_t *)OutP->ports) {
		OutP->portsType.msgtl_header.msgt_inline = FALSE;
		OutP->portsType.msgtl_header.msgt_deallocate = TRUE;
		OutP->portsType.msgtl_header.msgt_size = 32;
		OutP->portsP = portsP;
		msgh_simple = FALSE;
	} else {
		/* Resize mach_port_name_t array into mach_port_name_inlined_t. */
		/* Work in reverse order to avoid overriding subsequent entries. */
		mach_msg_type_number_t i;
		for(i = portsCnt; i > 0; i--) {
			mach_port_name_t tmp_port_name = portsP[i - 1];
			/* Clear the whole message with zeros. */
			OutP->ports[i - 1].kernel_port_do_not_use = 0;
			OutP->ports[i - 1].name = tmp_port_name;
		}
	}

	if (MACH_MSG_TYPE_PORT_ANY(portsPoly))
		msgh_simple = FALSE;

	OutP->portsType.msgtl_name = portsPoly;

	OutP->portsType.msgtl_number = portsCnt;
	msgh_size_delta = (OutP->portsType.msgtl_header.msgt_inline) ? 8 * portsCnt : sizeof(mach_port_t *);
	msgh_size = 80 + msgh_size_delta;
	OutP = (Reply *) ((char *) OutP + msgh_size_delta - 2048);

	OutP->intsType = intsType;

	if (intsP != ints) {
		OutP->intsType.msgtl_header.msgt_inline = FALSE;
		OutP->intsType.msgtl_header.msgt_deallocate = TRUE;
		OutP->intsP = intsP;
		msgh_simple = FALSE;
	}
	else {
		if (intsCnt) {
			memcpy(OutP->ints, ints, 4 * intsCnt);
		}
	}

	OutP->intsType.msgtl_number = intsCnt;
	msgh_size_delta = (OutP->intsType.msgtl_header.msgt_inline) ? (4 * intsCnt + 7) & ~7 : sizeof(int *);
	msgh_size += msgh_size_delta;
	OutP = (Reply *) ((char *) OutP + msgh_size_delta - 2048);

	OutP->offsetsType = offsetsType;

	if (offsetsP != offsets) {
		OutP->offsetsType.msgtl_header.msgt_inline = FALSE;
		OutP->offsetsType.msgtl_header.msgt_deallocate = TRUE;
		OutP->offsetsP = offsetsP;
		msgh_simple = FALSE;
	}
	else {
		if (offsetsCnt) {
			memcpy(OutP->offsets, offsets, 8 * offsetsCnt);
		}
	}

	OutP->offsetsType.msgtl_number = offsetsCnt;
	msgh_size_delta = (OutP->offsetsType.msgtl_header.msgt_inline) ? 8 * offsetsCnt : sizeof(loff_t *);
	msgh_size += msgh_size_delta;
	OutP = (Reply *) ((char *) OutP + msgh_size_delta - 2048);

	OutP->dataType = dataType;

	if (dataP != data) {
		OutP->dataType.msgtl_header.msgt_inline = FALSE;
		OutP->dataType.msgtl_header.msgt_deallocate = TRUE;
		OutP->dataP = dataP;
		msgh_simple = FALSE;
	}
	else {
		if (dataCnt) {
			memcpy(OutP->data, data, dataCnt);
		}
	}

	OutP->dataType.msgtl_number = dataCnt;
	msgh_size += (OutP->dataType.msgtl_header.msgt_inline) ? (dataCnt + 7) & ~7 : sizeof(char *);

	OutP = (Reply *) OutHeadP;
	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
	OutP->Head.msgh_size = msgh_size;
}

/* Default implementation of trivfs_S_file_get_storage_info */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_get_storage_info
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	portarray_t *ports,
	mach_msg_type_name_t *portsPoly,
	mach_msg_type_number_t *portsCnt,
	intarray_t *ints,
	mach_msg_type_number_t *intsCnt,
	off_array_t *offsets,
	mach_msg_type_number_t *offsetsCnt,
	data_t *data,
	mach_msg_type_number_t *dataCnt
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_getlinknode */
mig_internal void _Xfile_getlinknode
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t linknodeType;
		mach_port_name_inlined_t linknode;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_getlinknode
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t *linknode, mach_msg_type_name_t *linknodePoly);

	boolean_t msgh_simple = msgh_simple;
	const mach_msg_type_t linknodeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	trivfs_protid_t file;
	mach_port_t reply;
	mach_msg_type_name_t linknodePoly;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_getlinknode(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &OutP->linknode.name, &linknodePoly);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;
	OutP->Head.msgh_size = 64;

	OutP->linknodeType = linknodeType;

	if (MACH_MSG_TYPE_PORT_ANY(linknodePoly))
		msgh_simple = FALSE;

	OutP->linknodeType.msgt_name = linknodePoly;

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_file_getlinknode */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_getlinknode
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t *linknode,
	mach_msg_type_name_t *linknodePoly
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_getfh */
mig_internal void _Xfile_getfh
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_long_t filehandleType;
		union {
			char filehandle[2048];
			char *filehandleP;
		};
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_getfh
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, data_t *filehandle, mach_msg_type_number_t *filehandleCnt);

	boolean_t msgh_simple = msgh_simple;
	const mach_msg_type_long_t filehandleType = {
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

	trivfs_protid_t file;
	mach_port_t reply;
	mach_msg_type_number_t filehandleCnt;

	char *filehandleP;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	filehandleP = OutP->filehandle;
	filehandleCnt = 2048;

	OutP->RetCode = trivfs_S_file_getfh(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &filehandleP, &filehandleCnt);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;

	OutP->filehandleType = filehandleType;
	if (filehandleP != OutP->filehandle) {
		OutP->filehandleType.msgtl_header.msgt_inline = FALSE;
		OutP->filehandleType.msgtl_header.msgt_deallocate = TRUE;
		OutP->filehandleP = filehandleP;
		msgh_simple = FALSE;
	}

	OutP->filehandleType.msgtl_number = filehandleCnt;
	OutP->Head.msgh_size = 56 + ((OutP->filehandleType.msgtl_header.msgt_inline) ? (filehandleCnt + 7) & ~7 : sizeof(char *));

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_file_getfh */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_getfh
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	data_t *filehandle,
	mach_msg_type_number_t *filehandleCnt
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine dir_lookup */
mig_internal void _Xdir_lookup
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t file_nameType;
		string_t file_name;
		mach_msg_type_t flagsType;
		int flags;
		char flagsPad[4];
		mach_msg_type_t modeType;
		mode_t mode;
		char modePad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t do_retryType;
		retry_type do_retry;
		char do_retryPad[4];
		mach_msg_type_t retry_nameType;
		string_t retry_name;
		mach_msg_type_t resultType;
		mach_port_name_inlined_t result;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_dir_lookup
		(trivfs_protid_t start_dir, mach_port_t reply, mach_msg_type_name_t replyPoly, const_string_t file_name, int flags, mode_t mode, retry_type *do_retry, string_t retry_name, mach_port_t *result, mach_msg_type_name_t *resultPoly);

	boolean_t msgh_simple = msgh_simple;
	const mach_msg_type_t file_nameCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t flagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t modeCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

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

	const mach_msg_type_t resultType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	trivfs_protid_t start_dir;
	mach_port_t reply;
	mach_msg_type_name_t resultPoly;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 1096) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->file_nameType, &file_nameCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->flagsType, &flagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->modeType, &modeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		start_dir = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		start_dir = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	/* Ensure file_name is null-terminated */
	In0P->file_name[1023] = '\0';
	OutP->RetCode = trivfs_S_dir_lookup(start_dir, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->file_name, In0P->flags, In0P->mode, &OutP->do_retry, OutP->retry_name, &OutP->result.name, &resultPoly);
	trivfs_end_using_protid(start_dir);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;
	OutP->Head.msgh_size = 1112;

	OutP->do_retryType = do_retryType;

	OutP->retry_nameType = retry_nameType;

	OutP->resultType = resultType;

	if (MACH_MSG_TYPE_PORT_ANY(resultPoly))
		msgh_simple = FALSE;

	OutP->resultType.msgt_name = resultPoly;

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_dir_lookup */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_dir_lookup
(
	trivfs_protid_t start_dir,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	const_string_t file_name,
	int flags,
	mode_t mode,
	retry_type *do_retry,
	string_t retry_name,
	mach_port_t *result,
	mach_msg_type_name_t *resultPoly
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine dir_readdir */
mig_internal void _Xdir_readdir
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t entryType;
		int entry;
		char entryPad[4];
		mach_msg_type_t nentriesType;
		int nentries;
		char nentriesPad[4];
		mach_msg_type_t bufsizType;
		vm_size_t bufsiz;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_long_t dataType;
		union {
			char data[2048];
			char *dataP;
		};
		mach_msg_type_t amountType;
		int amount;
		char amountPad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_dir_readdir
		(trivfs_protid_t dir, mach_port_t reply, mach_msg_type_name_t replyPoly, data_t *data, mach_msg_type_number_t *dataCnt, boolean_t *dataDealloc, int entry, int nentries, vm_size_t bufsiz, int *amount);

	boolean_t msgh_simple = msgh_simple;
	unsigned int msgh_size_delta;

	const mach_msg_type_t entryCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t nentriesCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t bufsizCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_64,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_long_t dataType = {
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

	const mach_msg_type_t amountType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(int) == 4 * 1, "expected int to be size 4 * 1");

	trivfs_protid_t dir;
	mach_port_t reply;
	mach_msg_type_number_t dataCnt;
	boolean_t dataDealloc;
	int amount;

	char *dataP;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 80) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->entryType, &entryCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->nentriesType, &nentriesCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->bufsizType, &bufsizCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		dir = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		dir = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	dataP = OutP->data;
	dataCnt = 2048;

	OutP->RetCode = trivfs_S_dir_readdir(dir, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &dataP, &dataCnt, &dataDealloc, In0P->entry, In0P->nentries, In0P->bufsiz, &amount);
	trivfs_end_using_protid(dir);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;

	OutP->dataType = dataType;
	if (dataP != OutP->data) {
		OutP->dataType.msgtl_header.msgt_inline = FALSE;
		OutP->dataType.msgtl_header.msgt_deallocate = dataDealloc;
		OutP->dataP = dataP;
		msgh_simple = FALSE;
	}

	OutP->dataType.msgtl_number = dataCnt;
	msgh_size_delta = (OutP->dataType.msgtl_header.msgt_inline) ? (dataCnt + 7) & ~7 : sizeof(char *);
	OutP->Head.msgh_size = 72 + msgh_size_delta;
	OutP = (Reply *) ((char *) OutP + msgh_size_delta - 2048);

	OutP->amountType = amountType;

	OutP->amount = amount;

	OutP = (Reply *) OutHeadP;
	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_dir_readdir */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_dir_readdir
(
	trivfs_protid_t dir,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	data_t *data,
	mach_msg_type_number_t *dataCnt,
	boolean_t *dataDealloc,
	int entry,
	int nentries,
	vm_size_t bufsiz,
	int *amount
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine dir_mkdir */
mig_internal void _Xdir_mkdir
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t nameType;
		string_t name;
		mach_msg_type_t modeType;
		mode_t mode;
		char modePad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_dir_mkdir
		(trivfs_protid_t directory, mach_port_t reply, mach_msg_type_name_t replyPoly, const_string_t name, mode_t mode);

	const mach_msg_type_t nameCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t modeCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t directory;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 1080) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->nameType, &nameCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->modeType, &modeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		directory = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		directory = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	/* Ensure name is null-terminated */
	In0P->name[1023] = '\0';
	OutP->RetCode = trivfs_S_dir_mkdir(directory, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->name, In0P->mode);
	trivfs_end_using_protid(directory);
}

/* Default implementation of trivfs_S_dir_mkdir */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_dir_mkdir
(
	trivfs_protid_t directory,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	const_string_t name,
	mode_t mode
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine dir_rmdir */
mig_internal void _Xdir_rmdir
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t nameType;
		string_t name;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_dir_rmdir
		(trivfs_protid_t directory, mach_port_t reply, mach_msg_type_name_t replyPoly, const_string_t name);

	const mach_msg_type_t nameCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t directory;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 1064) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->nameType, &nameCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		directory = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		directory = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	/* Ensure name is null-terminated */
	In0P->name[1023] = '\0';
	OutP->RetCode = trivfs_S_dir_rmdir(directory, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->name);
	trivfs_end_using_protid(directory);
}

/* Default implementation of trivfs_S_dir_rmdir */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_dir_rmdir
(
	trivfs_protid_t directory,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	const_string_t name
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine dir_unlink */
mig_internal void _Xdir_unlink
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t nameType;
		string_t name;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_dir_unlink
		(trivfs_protid_t directory, mach_port_t reply, mach_msg_type_name_t replyPoly, const_string_t name);

	const mach_msg_type_t nameCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t directory;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 1064) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->nameType, &nameCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		directory = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		directory = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	/* Ensure name is null-terminated */
	In0P->name[1023] = '\0';
	OutP->RetCode = trivfs_S_dir_unlink(directory, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->name);
	trivfs_end_using_protid(directory);
}

/* Default implementation of trivfs_S_dir_unlink */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_dir_unlink
(
	trivfs_protid_t directory,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	const_string_t name
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine dir_link */
mig_internal void _Xdir_link
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t fileType;
		mach_port_name_inlined_t file;
		mach_msg_type_t nameType;
		string_t name;
		mach_msg_type_t exclType;
		int excl;
		char exclPad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_dir_link
		(trivfs_protid_t dir, mach_port_t reply, mach_msg_type_name_t replyPoly, trivfs_protid_t file, const_string_t name, int excl);

	const mach_msg_type_t fileCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t nameCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t exclCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t dir;
	mach_port_t reply;
	trivfs_protid_t file;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 1096) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->fileType, &fileCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->nameType, &nameCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->exclType, &exclCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		dir = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		dir = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	file = trivfs_begin_using_protid(In0P->file.name);

	/* Ensure name is null-terminated */
	In0P->name[1023] = '\0';
	OutP->RetCode = trivfs_S_dir_link(dir, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), file, In0P->name, In0P->excl);
	trivfs_end_using_protid(file);
	trivfs_end_using_protid(dir);
}

/* Default implementation of trivfs_S_dir_link */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_dir_link
(
	trivfs_protid_t dir,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	trivfs_protid_t file,
	const_string_t name,
	int excl
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine dir_rename */
mig_internal void _Xdir_rename
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t oldnameType;
		string_t oldname;
		mach_msg_type_t newdirectoryType;
		mach_port_name_inlined_t newdirectory;
		mach_msg_type_t newnameType;
		string_t newname;
		mach_msg_type_t exclType;
		int excl;
		char exclPad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_dir_rename
		(trivfs_protid_t olddirectory, mach_port_t reply, mach_msg_type_name_t replyPoly, const_string_t oldname, trivfs_protid_t newdirectory, const_string_t newname, int excl);

	const mach_msg_type_t oldnameCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t newdirectoryCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t newnameCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t exclCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t olddirectory;
	mach_port_t reply;
	trivfs_protid_t newdirectory;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 2128) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->oldnameType, &oldnameCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->newdirectoryType, &newdirectoryCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->newnameType, &newnameCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->exclType, &exclCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		olddirectory = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		olddirectory = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	/* Ensure oldname is null-terminated */
	In0P->oldname[1023] = '\0';
	newdirectory = trivfs_begin_using_protid(In0P->newdirectory.name);

	/* Ensure newname is null-terminated */
	In0P->newname[1023] = '\0';
	OutP->RetCode = trivfs_S_dir_rename(olddirectory, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->oldname, newdirectory, In0P->newname, In0P->excl);
	trivfs_end_using_protid(newdirectory);
	trivfs_end_using_protid(olddirectory);
}

/* Default implementation of trivfs_S_dir_rename */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_dir_rename
(
	trivfs_protid_t olddirectory,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	const_string_t oldname,
	trivfs_protid_t newdirectory,
	const_string_t newname,
	int excl
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine dir_mkfile */
mig_internal void _Xdir_mkfile
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t flagsType;
		int flags;
		char flagsPad[4];
		mach_msg_type_t modeType;
		mode_t mode;
		char modePad[4];
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t newnodeType;
		mach_port_name_inlined_t newnode;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_dir_mkfile
		(trivfs_protid_t directory, mach_port_t reply, mach_msg_type_name_t replyPoly, int flags, mode_t mode, mach_port_t *newnode, mach_msg_type_name_t *newnodePoly);

	boolean_t msgh_simple = msgh_simple;
	const mach_msg_type_t flagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t modeCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t newnodeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	trivfs_protid_t directory;
	mach_port_t reply;
	mach_msg_type_name_t newnodePoly;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 64) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->flagsType, &flagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->modeType, &modeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		directory = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		directory = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_dir_mkfile(directory, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->flags, In0P->mode, &OutP->newnode.name, &newnodePoly);
	trivfs_end_using_protid(directory);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;
	OutP->Head.msgh_size = 64;

	OutP->newnodeType = newnodeType;

	if (MACH_MSG_TYPE_PORT_ANY(newnodePoly))
		msgh_simple = FALSE;

	OutP->newnodeType.msgt_name = newnodePoly;

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_dir_mkfile */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_dir_mkfile
(
	trivfs_protid_t directory,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int flags,
	mode_t mode,
	mach_port_t *newnode,
	mach_msg_type_name_t *newnodePoly
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine dir_notice_changes */
mig_internal void _Xdir_notice_changes
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t portType;
		mach_port_name_inlined_t port;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_dir_notice_changes
		(trivfs_protid_t directory, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t port);

	const mach_msg_type_t portCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t directory;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 48) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->portType, &portCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		directory = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		directory = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_dir_notice_changes(directory, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->port.name);
	trivfs_end_using_protid(directory);
}

/* Default implementation of trivfs_S_dir_notice_changes */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_dir_notice_changes
(
	trivfs_protid_t directory,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t port
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_set_translator */
mig_internal void _Xfile_set_translator
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t passive_flagsType;
		int passive_flags;
		char passive_flagsPad[4];
		mach_msg_type_t active_flagsType;
		int active_flags;
		char active_flagsPad[4];
		mach_msg_type_t oldtrans_flagsType;
		int oldtrans_flags;
		char oldtrans_flagsPad[4];
		mach_msg_type_long_t passiveType;
		union {
			char passive[2048];
			char *passiveP;
		};
		mach_msg_type_t activeType;
		mach_port_name_inlined_t active;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Request *In1P;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_set_translator
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, int passive_flags, int active_flags, int oldtrans_flags, const_data_t passive, mach_msg_type_number_t passiveCnt, mach_port_t active);

	unsigned int msgh_size;
	unsigned int msgh_size_delta;

	const mach_msg_type_t passive_flagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t active_flagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t oldtrans_flagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t activeCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t file;
	mach_port_t reply;

#if	TypeCheck
	msgh_size = In0P->Head.msgh_size;
	if (mig_unlikely ((msgh_size < 104) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->passive_flagsType, &passive_flagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->active_flagsType, &active_flagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->oldtrans_flagsType, &oldtrans_flagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely ((In0P->passiveType.msgtl_header.msgt_longform != TRUE) ||
	    (In0P->passiveType.msgtl_name != MACH_MSG_TYPE_CHAR) ||
	    (In0P->passiveType.msgtl_size != 8)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In0P->passiveType.msgtl_header.msgt_inline) ? (In0P->passiveType.msgtl_number + 7) & ~7 : sizeof(char *);
#if	TypeCheck
	if (mig_unlikely (msgh_size != 104 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	In1P = (Request *) ((char *) In0P + msgh_size_delta - 2048);

#if	TypeCheck
	if (BAD_TYPECHECK(&In1P->activeType, &activeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_set_translator(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->passive_flags, In0P->active_flags, In0P->oldtrans_flags, (In0P->passiveType.msgtl_header.msgt_inline) ? In0P->passive : In0P->passiveP, In0P->passiveType.msgtl_number, In1P->active.name);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In0P->passiveType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In0P->passiveP,  In0P->passiveType.msgtl_number);
	trivfs_end_using_protid(file);
}

/* Default implementation of trivfs_S_file_set_translator */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_set_translator
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int passive_flags,
	int active_flags,
	int oldtrans_flags,
	const_data_t passive,
	mach_msg_type_number_t passiveCnt,
	mach_port_t active
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_get_translator */
mig_internal void _Xfile_get_translator
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_long_t translatorType;
		union {
			char translator[2048];
			char *translatorP;
		};
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_get_translator
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, data_t *translator, mach_msg_type_number_t *translatorCnt);

	boolean_t msgh_simple = msgh_simple;
	const mach_msg_type_long_t translatorType = {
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

	trivfs_protid_t file;
	mach_port_t reply;
	mach_msg_type_number_t translatorCnt;

	char *translatorP;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	translatorP = OutP->translator;
	translatorCnt = 2048;

	OutP->RetCode = trivfs_S_file_get_translator(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &translatorP, &translatorCnt);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;

	OutP->translatorType = translatorType;
	if (translatorP != OutP->translator) {
		OutP->translatorType.msgtl_header.msgt_inline = FALSE;
		OutP->translatorType.msgtl_header.msgt_deallocate = TRUE;
		OutP->translatorP = translatorP;
		msgh_simple = FALSE;
	}

	OutP->translatorType.msgtl_number = translatorCnt;
	OutP->Head.msgh_size = 56 + ((OutP->translatorType.msgtl_header.msgt_inline) ? (translatorCnt + 7) & ~7 : sizeof(char *));

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_file_get_translator */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_get_translator
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	data_t *translator,
	mach_msg_type_number_t *translatorCnt
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_get_translator_cntl */
mig_internal void _Xfile_get_translator_cntl
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t translator_cntlType;
		mach_port_name_inlined_t translator_cntl;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_get_translator_cntl
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t *translator_cntl, mach_msg_type_name_t *translator_cntlPoly);

	boolean_t msgh_simple = msgh_simple;
	const mach_msg_type_t translator_cntlType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	trivfs_protid_t file;
	mach_port_t reply;
	mach_msg_type_name_t translator_cntlPoly;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_get_translator_cntl(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &OutP->translator_cntl.name, &translator_cntlPoly);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;
	OutP->Head.msgh_size = 64;

	OutP->translator_cntlType = translator_cntlType;

	if (MACH_MSG_TYPE_PORT_ANY(translator_cntlPoly))
		msgh_simple = FALSE;

	OutP->translator_cntlType.msgt_name = translator_cntlPoly;

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_file_get_translator_cntl */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_get_translator_cntl
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t *translator_cntl,
	mach_msg_type_name_t *translator_cntlPoly
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_get_fs_options */
mig_internal void _Xfile_get_fs_options
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_long_t optionsType;
		union {
			char options[2048];
			char *optionsP;
		};
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_get_fs_options
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, data_t *options, mach_msg_type_number_t *optionsCnt);

	boolean_t msgh_simple = msgh_simple;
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

	trivfs_protid_t file;
	mach_port_t reply;
	mach_msg_type_number_t optionsCnt;

	char *optionsP;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	optionsP = OutP->options;
	optionsCnt = 2048;

	OutP->RetCode = trivfs_S_file_get_fs_options(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &optionsP, &optionsCnt);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;

	OutP->optionsType = optionsType;
	if (optionsP != OutP->options) {
		OutP->optionsType.msgtl_header.msgt_inline = FALSE;
		OutP->optionsType.msgtl_header.msgt_deallocate = TRUE;
		OutP->optionsP = optionsP;
		msgh_simple = FALSE;
	}

	OutP->optionsType.msgtl_number = optionsCnt;
	OutP->Head.msgh_size = 56 + ((OutP->optionsType.msgtl_header.msgt_inline) ? (optionsCnt + 7) & ~7 : sizeof(char *));

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_file_get_fs_options */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_get_fs_options
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	data_t *options,
	mach_msg_type_number_t *optionsCnt
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_reparent */
mig_internal void _Xfile_reparent
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t parentType;
		mach_port_name_inlined_t parent;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t new_fileType;
		mach_port_name_inlined_t new_file;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_reparent
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t parent, mach_port_t *new_file, mach_msg_type_name_t *new_filePoly);

	boolean_t msgh_simple = msgh_simple;
	const mach_msg_type_t parentCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t new_fileType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_POLYMORPHIC,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(mach_port_name_inlined_t) == 8 * 1, "expected mach_port_name_inlined_t to be size 8 * 1");

	trivfs_protid_t file;
	mach_port_t reply;
	mach_port_t parent;
	mach_msg_type_name_t new_filePoly;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 48) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->parentType, &parentCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	parent = In0P->parent.name;

	OutP->RetCode = trivfs_S_file_reparent(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), parent, &OutP->new_file.name, &new_filePoly);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;
	OutP->Head.msgh_size = 64;

	OutP->new_fileType = new_fileType;

	if (MACH_MSG_TYPE_PORT_ANY(new_filePoly))
		msgh_simple = FALSE;

	OutP->new_fileType.msgt_name = new_filePoly;

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_file_reparent */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_reparent
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t parent,
	mach_port_t *new_file,
	mach_msg_type_name_t *new_filePoly
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_exec_paths */
mig_internal void _Xfile_exec_paths
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t exec_taskType;
		mach_port_name_inlined_t exec_task;
		mach_msg_type_t flagsType;
		int flags;
		char flagsPad[4];
		mach_msg_type_t pathType;
		string_t path;
		mach_msg_type_t abspathType;
		string_t abspath;
		mach_msg_type_long_t argvType;
		union {
			char argv[2048];
			char *argvP;
		};
		mach_msg_type_long_t envpType;
		union {
			char envp[2048];
			char *envpP;
		};
		mach_msg_type_long_t fdarrayType;
		union {
			mach_port_name_inlined_t fdarray[256];
			mach_port_t *fdarrayP;
		};
		mach_msg_type_long_t portarrayType;
		union {
			mach_port_name_inlined_t portarray[256];
			mach_port_t *portarrayP;
		};
		mach_msg_type_long_t intarrayType;
		union {
			int intarray[512];
			int *intarrayP;
		};
		mach_msg_type_long_t deallocnamesType;
		union {
			mach_port_name_t deallocnames[512];
			mach_port_name_t *deallocnamesP;
		};
		mach_msg_type_long_t destroynamesType;
		union {
			mach_port_name_t destroynames[512];
			mach_port_name_t *destroynamesP;
		};
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Request *In1P;
	Request *In2P;
	Request *In3P;
	Request *In4P;
	Request *In5P;
	Request *In6P;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_exec_paths
		(trivfs_protid_t exec_file, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t exec_task, int flags, const_string_t path, const_string_t abspath, const_data_t argv, mach_msg_type_number_t argvCnt, const_data_t envp, mach_msg_type_number_t envpCnt, const_portarray_t fdarray, mach_msg_type_number_t fdarrayCnt, const_portarray_t portarray, mach_msg_type_number_t portarrayCnt, const_intarray_t intarray, mach_msg_type_number_t intarrayCnt, const_mach_port_name_array_t deallocnames, mach_msg_type_number_t deallocnamesCnt, const_mach_port_name_array_t destroynames, mach_msg_type_number_t destroynamesCnt);

	unsigned int msgh_size;
	unsigned int msgh_size_delta;

	const mach_msg_type_t exec_taskCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t flagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t pathCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t abspathCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_STRING_C,
		.msgt_size =		8,
		.msgt_number =		1024,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t exec_file;
	mach_port_t reply;

	mach_port_t *fdarrayP;
	mach_port_t *portarrayP;

#if	TypeCheck
	msgh_size = In0P->Head.msgh_size;
	if (mig_unlikely ((msgh_size < 2184) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->exec_taskType, &exec_taskCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->flagsType, &flagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->pathType, &pathCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->abspathType, &abspathCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely ((In0P->argvType.msgtl_header.msgt_longform != TRUE) ||
	    (In0P->argvType.msgtl_name != MACH_MSG_TYPE_CHAR) ||
	    (In0P->argvType.msgtl_size != 8)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In0P->argvType.msgtl_header.msgt_inline) ? (In0P->argvType.msgtl_number + 7) & ~7 : sizeof(char *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 2184 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In1P = (Request *) ((char *) In0P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In1P->envpType.msgtl_header.msgt_longform != TRUE) ||
	    (In1P->envpType.msgtl_name != MACH_MSG_TYPE_CHAR) ||
	    (In1P->envpType.msgtl_size != 8)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In1P->envpType.msgtl_header.msgt_inline) ? (In1P->envpType.msgtl_number + 7) & ~7 : sizeof(char *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 2184 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In2P = (Request *) ((char *) In1P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In2P->fdarrayType.msgtl_header.msgt_longform != TRUE) ||
	    (In2P->fdarrayType.msgtl_name != MACH_MSG_TYPE_PORT_SEND) ||
	    (In2P->fdarrayType.msgtl_size != 64 && In2P->fdarrayType.msgtl_header.msgt_inline == TRUE) || 
	    (In2P->fdarrayType.msgtl_size != 32 && In2P->fdarrayType.msgtl_header.msgt_inline == FALSE)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In2P->fdarrayType.msgtl_header.msgt_inline) ? 8 * In2P->fdarrayType.msgtl_number : sizeof(mach_port_t *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 2184 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In3P = (Request *) ((char *) In2P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In3P->portarrayType.msgtl_header.msgt_longform != TRUE) ||
	    (In3P->portarrayType.msgtl_name != MACH_MSG_TYPE_PORT_SEND) ||
	    (In3P->portarrayType.msgtl_size != 64 && In3P->portarrayType.msgtl_header.msgt_inline == TRUE) || 
	    (In3P->portarrayType.msgtl_size != 32 && In3P->portarrayType.msgtl_header.msgt_inline == FALSE)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In3P->portarrayType.msgtl_header.msgt_inline) ? 8 * In3P->portarrayType.msgtl_number : sizeof(mach_port_t *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 2184 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In4P = (Request *) ((char *) In3P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In4P->intarrayType.msgtl_header.msgt_longform != TRUE) ||
	    (In4P->intarrayType.msgtl_name != MACH_MSG_TYPE_INTEGER_32) ||
	    (In4P->intarrayType.msgtl_size != 32)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In4P->intarrayType.msgtl_header.msgt_inline) ? (4 * In4P->intarrayType.msgtl_number + 7) & ~7 : sizeof(int *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 2184 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In5P = (Request *) ((char *) In4P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In5P->deallocnamesType.msgtl_header.msgt_longform != TRUE) ||
	    (In5P->deallocnamesType.msgtl_name != MACH_MSG_TYPE_PORT_NAME) ||
	    (In5P->deallocnamesType.msgtl_size != 32)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In5P->deallocnamesType.msgtl_header.msgt_inline) ? (4 * In5P->deallocnamesType.msgtl_number + 7) & ~7 : sizeof(mach_port_name_t *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 2184 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In6P = (Request *) ((char *) In5P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In6P->destroynamesType.msgtl_header.msgt_longform != TRUE) ||
	    (In6P->destroynamesType.msgtl_name != MACH_MSG_TYPE_PORT_NAME) ||
	    (In6P->destroynamesType.msgtl_size != 32)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely (msgh_size != 2184 + ((In6P->destroynamesType.msgtl_header.msgt_inline) ? (4 * In6P->destroynamesType.msgtl_number + 7) & ~7 : sizeof(mach_port_name_t *))))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		exec_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		exec_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	/* Ensure path is null-terminated */
	In0P->path[1023] = '\0';
	/* Ensure abspath is null-terminated */
	In0P->abspath[1023] = '\0';
	if (In2P->fdarrayType.msgtl_header.msgt_inline) {
		fdarrayP = (mach_port_t *)In2P->fdarray;
		mach_msg_type_number_t i;
		/* Resizes the mach_port_name_inlined_t input array as an array of mach_port_name_t. */
		for (i = 1; i < In2P->fdarrayType.msgtl_number; i++) {
			fdarrayP[i] = In2P->fdarray[i].name;
		}
	} else {
		fdarrayP = In2P->fdarrayP;
	}
	if (In3P->portarrayType.msgtl_header.msgt_inline) {
		portarrayP = (mach_port_t *)In3P->portarray;
		mach_msg_type_number_t i;
		/* Resizes the mach_port_name_inlined_t input array as an array of mach_port_name_t. */
		for (i = 1; i < In3P->portarrayType.msgtl_number; i++) {
			portarrayP[i] = In3P->portarray[i].name;
		}
	} else {
		portarrayP = In3P->portarrayP;
	}
	OutP->RetCode = trivfs_S_file_exec_paths(exec_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->exec_task.name, In0P->flags, In0P->path, In0P->abspath, (In0P->argvType.msgtl_header.msgt_inline) ? In0P->argv : In0P->argvP, In0P->argvType.msgtl_number, (In1P->envpType.msgtl_header.msgt_inline) ? In1P->envp : In1P->envpP, In1P->envpType.msgtl_number, fdarrayP, In2P->fdarrayType.msgtl_number, portarrayP, In3P->portarrayType.msgtl_number, (In4P->intarrayType.msgtl_header.msgt_inline) ? In4P->intarray : In4P->intarrayP, In4P->intarrayType.msgtl_number, (In5P->deallocnamesType.msgtl_header.msgt_inline) ? In5P->deallocnames : In5P->deallocnamesP, In5P->deallocnamesType.msgtl_number, (In6P->destroynamesType.msgtl_header.msgt_inline) ? In6P->destroynames : In6P->destroynamesP, In6P->destroynamesType.msgtl_number);
	if (OutP->RetCode != KERN_SUCCESS && In3P->portarrayType.msgtl_header.msgt_inline) {
		mach_msg_type_number_t i;
		/* Restore the mach_port_name_inlined_t input array for message destruction. */
		for (i = In3P->portarrayType.msgtl_number; i > 1; i--) {
			In3P->portarray[i-1].name = portarrayP[i-1];
		}
	}
	if (OutP->RetCode != KERN_SUCCESS && In2P->fdarrayType.msgtl_header.msgt_inline) {
		mach_msg_type_number_t i;
		/* Restore the mach_port_name_inlined_t input array for message destruction. */
		for (i = In2P->fdarrayType.msgtl_number; i > 1; i--) {
			In2P->fdarray[i-1].name = fdarrayP[i-1];
		}
	}
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In6P->destroynamesType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In6P->destroynamesP, 4 *  In6P->destroynamesType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In5P->deallocnamesType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In5P->deallocnamesP, 4 *  In5P->deallocnamesType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In4P->intarrayType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In4P->intarrayP, 4 *  In4P->intarrayType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In3P->portarrayType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In3P->portarrayP, 4 *  In3P->portarrayType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In2P->fdarrayType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In2P->fdarrayP, 4 *  In2P->fdarrayType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In1P->envpType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In1P->envpP,  In1P->envpType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In0P->argvType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In0P->argvP,  In0P->argvType.msgtl_number);
	trivfs_end_using_protid(exec_file);
}

/* Default implementation of trivfs_S_file_exec_paths */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_exec_paths
(
	trivfs_protid_t exec_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t exec_task,
	int flags,
	const_string_t path,
	const_string_t abspath,
	const_data_t argv,
	mach_msg_type_number_t argvCnt,
	const_data_t envp,
	mach_msg_type_number_t envpCnt,
	const_portarray_t fdarray,
	mach_msg_type_number_t fdarrayCnt,
	const_portarray_t portarray,
	mach_msg_type_number_t portarrayCnt,
	const_intarray_t intarray,
	mach_msg_type_number_t intarrayCnt,
	const_mach_port_name_array_t deallocnames,
	mach_msg_type_number_t deallocnamesCnt,
	const_mach_port_name_array_t destroynames,
	mach_msg_type_number_t destroynamesCnt
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_utimens */
mig_internal void _Xfile_utimens
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t new_atimeType;
		timespec_t new_atime;
		mach_msg_type_t new_mtimeType;
		timespec_t new_mtime;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_utimens
		(trivfs_protid_t utimes_file, mach_port_t reply, mach_msg_type_name_t replyPoly, timespec_t new_atime, timespec_t new_mtime);

	const mach_msg_type_t new_atimeCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_64,
		.msgt_size =		64,
		.msgt_number =		2,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t new_mtimeCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_64,
		.msgt_size =		64,
		.msgt_number =		2,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_protid_t utimes_file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 80) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->new_atimeType, &new_atimeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->new_mtimeType, &new_mtimeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		utimes_file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		utimes_file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_utimens(utimes_file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->new_atime, In0P->new_mtime);
	trivfs_end_using_protid(utimes_file);
}

/* Default implementation of trivfs_S_file_utimens */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_utimens
(
	trivfs_protid_t utimes_file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	timespec_t new_atime,
	timespec_t new_mtime
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine file_record_lock */
mig_internal void _Xfile_record_lock
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t cmdType;
		int cmd;
		char cmdPad[4];
		mach_msg_type_t flock64Type;
		flock_t flock64;
		mach_msg_type_t rendezvousType;
		mach_port_name_inlined_t rendezvous;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t flock64Type;
		flock_t flock64;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_file_record_lock
		(trivfs_protid_t file, mach_port_t reply, mach_msg_type_name_t replyPoly, int cmd, flock_t *flock64, mach_port_t rendezvous);

	const mach_msg_type_t cmdCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t flock64Check = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_64,
		.msgt_size =		64,
		.msgt_number =		4,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t rendezvousCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t flock64Type = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_64,
		.msgt_size =		64,
		.msgt_number =		4,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(flock_t) == 8 * 4, "expected flock_t to be size 8 * 4");

	trivfs_protid_t file;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 104) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->cmdType, &cmdCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->flock64Type, &flock64Check))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->rendezvousType, &rendezvousCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		file = trivfs_begin_using_protid_payload(In0P->Head.msgh_protected_payload);
	else
		file = trivfs_begin_using_protid(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_file_record_lock(file, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->cmd, &In0P->flock64, In0P->rendezvous.name);
	trivfs_end_using_protid(file);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	OutP->Head.msgh_size = 88;

	OutP->flock64Type = flock64Type;

	OutP->flock64 = In0P->flock64;
}

/* Default implementation of trivfs_S_file_record_lock */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_file_record_lock
(
	trivfs_protid_t file,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int cmd,
	flock_t *flock64,
	mach_port_t rendezvous
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

mig_routine_t trivfs_fs_server_routines[] = {
		_Xfile_exec,
		_Xfile_chown,
		_Xfile_chauthor,
		_Xfile_chmod,
		_Xfile_chflags,
		_Xfile_utimes,
		_Xfile_set_size,
		_Xfile_lock,
		_Xfile_lock_stat,
		_Xfile_check_access,
		_Xfile_notice_changes,
		_Xfile_getcontrol,
		_Xfile_statfs,
		_Xfile_sync,
		_Xfile_syncfs,
		_Xfile_get_storage_info,
		_Xfile_getlinknode,
		_Xfile_getfh,
		_Xdir_lookup,
		_Xdir_readdir,
		_Xdir_mkdir,
		_Xdir_rmdir,
		_Xdir_unlink,
		_Xdir_link,
		_Xdir_rename,
		_Xdir_mkfile,
		_Xdir_notice_changes,
		_Xfile_set_translator,
		_Xfile_get_translator,
		_Xfile_get_translator_cntl,
		_Xfile_get_fs_options,
		_Xfile_reparent,
		0,
		0,
		_Xfile_exec_paths,
		_Xfile_utimens,
		_Xfile_record_lock,
};

mig_external boolean_t trivfs_fs_server
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	mach_msg_header_t *InP =  InHeadP;
	mig_reply_header_t *OutP = (mig_reply_header_t *) OutHeadP;

	const mach_msg_type_t RetCodeType = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};
	_Static_assert(sizeof(kern_return_t) == 4 * 1, "expected kern_return_t to be size 4 * 1");

	mig_routine_t routine;

	OutP->Head.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REPLY(InP->msgh_bits), 0);
	OutP->Head.msgh_size = sizeof *OutP;
	OutP->Head.msgh_remote_port = InP->msgh_reply_port;
	OutP->Head.msgh_local_port = MACH_PORT_NULL;
	OutP->Head.msgh_seqno = 0;
	OutP->Head.msgh_id = InP->msgh_id + 100;

	OutP->RetCodeType = RetCodeType;

	if ((InP->msgh_id > 20036) || (InP->msgh_id < 20000) ||
	    ((routine = trivfs_fs_server_routines[InP->msgh_id - 20000]) == 0)) {
		OutP->RetCode = MIG_BAD_ID;
		return FALSE;
	}
	(*routine) (InP, &OutP->Head);
	return TRUE;
}

