/* Module fsys */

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

/* Routine fsys_startup */
mig_internal void _Xfsys_startup
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t openflagsType;
		int openflags;
		char openflagsPad[4];
		mach_msg_type_t control_portType;
		mach_port_name_inlined_t control_port;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t realnodeType;
		mach_port_name_inlined_t realnode;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_fsys_startup
		(mach_port_t bootstrap, mach_port_t reply, mach_msg_type_name_t replyPoly, int openflags, mach_port_t control_port, mach_port_t *realnode, mach_msg_type_name_t *realnodePoly);

	boolean_t msgh_simple = msgh_simple;
	const mach_msg_type_t openflagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t control_portCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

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

	mach_port_t bootstrap;
	mach_port_t reply;
	mach_msg_type_name_t realnodePoly;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 64) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->openflagsType, &openflagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->control_portType, &control_portCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		bootstrap = ports_payload_get_name(In0P->Head.msgh_protected_payload);
	else
		bootstrap = In0P->Head.msgh_request_port;
	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_fsys_startup(bootstrap, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->openflags, In0P->control_port.name, &OutP->realnode.name, &realnodePoly);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;
	OutP->Head.msgh_size = 64;

	OutP->realnodeType = realnodeType;

	if (MACH_MSG_TYPE_PORT_ANY(realnodePoly))
		msgh_simple = FALSE;

	OutP->realnodeType.msgt_name = realnodePoly;

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_fsys_startup */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_startup
(
	mach_port_t bootstrap,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int openflags,
	mach_port_t control_port,
	mach_port_t *realnode,
	mach_msg_type_name_t *realnodePoly
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_goaway */
mig_internal void _Xfsys_goaway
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
	mig_external kern_return_t trivfs_S_fsys_goaway
		(trivfs_control_t fsys, mach_port_t reply, mach_msg_type_name_t replyPoly, int flags);

	const mach_msg_type_t flagsCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_control_t fsys;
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
		fsys = trivfs_begin_using_control_payload(In0P->Head.msgh_protected_payload);
	else
		fsys = trivfs_begin_using_control(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_fsys_goaway(fsys, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->flags);
	trivfs_end_using_control(fsys);
}

/* Default implementation of trivfs_S_fsys_goaway */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_goaway
(
	trivfs_control_t fsys,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int flags
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_getroot */
mig_internal void _Xfsys_getroot
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t dotdot_nodeType;
		mach_port_name_inlined_t dotdot_node;
		mach_msg_type_long_t gen_uidsType;
		union {
			uid_t gen_uids[512];
			uid_t *gen_uidsP;
		};
		mach_msg_type_long_t gen_gidsType;
		union {
			uid_t gen_gids[512];
			uid_t *gen_gidsP;
		};
		mach_msg_type_t flagsType;
		int flags;
		char flagsPad[4];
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
		mach_msg_type_t fileType;
		mach_port_name_inlined_t file;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Request *In1P;
	Request *In2P;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_fsys_getroot
		(trivfs_control_t fsys, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t dotdot_node, const_idarray_t gen_uids, mach_msg_type_number_t gen_uidsCnt, const_idarray_t gen_gids, mach_msg_type_number_t gen_gidsCnt, int flags, retry_type *do_retry, string_t retry_name, mach_port_t *file, mach_msg_type_name_t *filePoly);

	boolean_t msgh_simple = msgh_simple;
	unsigned int msgh_size;
	unsigned int msgh_size_delta;

	const mach_msg_type_t dotdot_nodeCheck = {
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

	trivfs_control_t fsys;
	mach_port_t reply;
	mach_msg_type_name_t filePoly;

#if	TypeCheck
	msgh_size = In0P->Head.msgh_size;
	if (mig_unlikely ((msgh_size < 80) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->dotdot_nodeType, &dotdot_nodeCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely ((In0P->gen_uidsType.msgtl_header.msgt_longform != TRUE) ||
	    (In0P->gen_uidsType.msgtl_name != MACH_MSG_TYPE_INTEGER_32) ||
	    (In0P->gen_uidsType.msgtl_size != 32)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In0P->gen_uidsType.msgtl_header.msgt_inline) ? (4 * In0P->gen_uidsType.msgtl_number + 7) & ~7 : sizeof(uid_t *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 80 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In1P = (Request *) ((char *) In0P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In1P->gen_gidsType.msgtl_header.msgt_longform != TRUE) ||
	    (In1P->gen_gidsType.msgtl_name != MACH_MSG_TYPE_INTEGER_32) ||
	    (In1P->gen_gidsType.msgtl_size != 32)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In1P->gen_gidsType.msgtl_header.msgt_inline) ? (4 * In1P->gen_gidsType.msgtl_number + 7) & ~7 : sizeof(uid_t *);
#if	TypeCheck
	if (mig_unlikely (msgh_size != 80 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	In2P = (Request *) ((char *) In1P + msgh_size_delta - 2048);

#if	TypeCheck
	if (BAD_TYPECHECK(&In2P->flagsType, &flagsCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		fsys = trivfs_begin_using_control_payload(In0P->Head.msgh_protected_payload);
	else
		fsys = trivfs_begin_using_control(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_fsys_getroot(fsys, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->dotdot_node.name, (In0P->gen_uidsType.msgtl_header.msgt_inline) ? In0P->gen_uids : In0P->gen_uidsP, In0P->gen_uidsType.msgtl_number, (In1P->gen_gidsType.msgtl_header.msgt_inline) ? In1P->gen_gids : In1P->gen_gidsP, In1P->gen_gidsType.msgtl_number, In2P->flags, &OutP->do_retry, OutP->retry_name, &OutP->file.name, &filePoly);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In1P->gen_gidsType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In1P->gen_gidsP, 4 *  In1P->gen_gidsType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In0P->gen_uidsType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In0P->gen_uidsP, 4 *  In0P->gen_uidsType.msgtl_number);
	trivfs_end_using_control(fsys);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;
	OutP->Head.msgh_size = 1112;

	OutP->do_retryType = do_retryType;

	OutP->retry_nameType = retry_nameType;

	OutP->fileType = fileType;

	if (MACH_MSG_TYPE_PORT_ANY(filePoly))
		msgh_simple = FALSE;

	OutP->fileType.msgt_name = filePoly;

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_fsys_getroot */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_getroot
(
	trivfs_control_t fsys,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t dotdot_node,
	const_idarray_t gen_uids,
	mach_msg_type_number_t gen_uidsCnt,
	const_idarray_t gen_gids,
	mach_msg_type_number_t gen_gidsCnt,
	int flags,
	retry_type *do_retry,
	string_t retry_name,
	mach_port_t *file,
	mach_msg_type_name_t *filePoly
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_getfile */
mig_internal void _Xfsys_getfile
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_long_t gen_uidsType;
		union {
			uid_t gen_uids[512];
			uid_t *gen_uidsP;
		};
		mach_msg_type_long_t gen_gidsType;
		union {
			uid_t gen_gids[512];
			uid_t *gen_gidsP;
		};
		mach_msg_type_long_t filehandleType;
		union {
			char filehandle[2048];
			char *filehandleP;
		};
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
		mach_msg_type_t fileType;
		mach_port_name_inlined_t file;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Request *In1P;
	Request *In2P;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_fsys_getfile
		(trivfs_control_t fsys, mach_port_t reply, mach_msg_type_name_t replyPoly, const_idarray_t gen_uids, mach_msg_type_number_t gen_uidsCnt, const_idarray_t gen_gids, mach_msg_type_number_t gen_gidsCnt, const_data_t filehandle, mach_msg_type_number_t filehandleCnt, mach_port_t *file, mach_msg_type_name_t *filePoly);

	boolean_t msgh_simple = msgh_simple;
	unsigned int msgh_size;
	unsigned int msgh_size_delta;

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

	trivfs_control_t fsys;
	mach_port_t reply;
	mach_msg_type_name_t filePoly;

#if	TypeCheck
	msgh_size = In0P->Head.msgh_size;
	msgh_simple = !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX);
	if (mig_unlikely ((msgh_size < 56)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely ((In0P->gen_uidsType.msgtl_header.msgt_longform != TRUE) ||
	    (In0P->gen_uidsType.msgtl_name != MACH_MSG_TYPE_INTEGER_32) ||
	    (In0P->gen_uidsType.msgtl_size != 32)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In0P->gen_uidsType.msgtl_header.msgt_inline) ? (4 * In0P->gen_uidsType.msgtl_number + 7) & ~7 : sizeof(uid_t *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 56 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In1P = (Request *) ((char *) In0P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In1P->gen_gidsType.msgtl_header.msgt_longform != TRUE) ||
	    (In1P->gen_gidsType.msgtl_name != MACH_MSG_TYPE_INTEGER_32) ||
	    (In1P->gen_gidsType.msgtl_size != 32)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In1P->gen_gidsType.msgtl_header.msgt_inline) ? (4 * In1P->gen_gidsType.msgtl_number + 7) & ~7 : sizeof(uid_t *);
#if	TypeCheck
	if (mig_unlikely (msgh_size < 56 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
	msgh_size -= msgh_size_delta;
#endif	/* TypeCheck */

	In2P = (Request *) ((char *) In1P + msgh_size_delta - 2048);

#if	TypeCheck
	if (mig_unlikely ((In2P->filehandleType.msgtl_header.msgt_longform != TRUE) ||
	    (In2P->filehandleType.msgtl_name != MACH_MSG_TYPE_CHAR) ||
	    (In2P->filehandleType.msgtl_size != 8)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely (msgh_size != 56 + ((In2P->filehandleType.msgtl_header.msgt_inline) ? (In2P->filehandleType.msgtl_number + 7) & ~7 : sizeof(char *))))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		fsys = trivfs_begin_using_control_payload(In0P->Head.msgh_protected_payload);
	else
		fsys = trivfs_begin_using_control(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_fsys_getfile(fsys, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), (In0P->gen_uidsType.msgtl_header.msgt_inline) ? In0P->gen_uids : In0P->gen_uidsP, In0P->gen_uidsType.msgtl_number, (In1P->gen_gidsType.msgtl_header.msgt_inline) ? In1P->gen_gids : In1P->gen_gidsP, In1P->gen_gidsType.msgtl_number, (In2P->filehandleType.msgtl_header.msgt_inline) ? In2P->filehandle : In2P->filehandleP, In2P->filehandleType.msgtl_number, &OutP->file.name, &filePoly);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In2P->filehandleType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In2P->filehandleP,  In2P->filehandleType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In1P->gen_gidsType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In1P->gen_gidsP, 4 *  In1P->gen_gidsType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In0P->gen_uidsType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In0P->gen_uidsP, 4 *  In0P->gen_uidsType.msgtl_number);
	trivfs_end_using_control(fsys);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;
	OutP->Head.msgh_size = 64;

	OutP->fileType = fileType;

	if (MACH_MSG_TYPE_PORT_ANY(filePoly))
		msgh_simple = FALSE;

	OutP->fileType.msgt_name = filePoly;

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_fsys_getfile */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_getfile
(
	trivfs_control_t fsys,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	const_idarray_t gen_uids,
	mach_msg_type_number_t gen_uidsCnt,
	const_idarray_t gen_gids,
	mach_msg_type_number_t gen_gidsCnt,
	const_data_t filehandle,
	mach_msg_type_number_t filehandleCnt,
	mach_port_t *file,
	mach_msg_type_name_t *filePoly
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_syncfs */
mig_internal void _Xfsys_syncfs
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
	mig_external kern_return_t trivfs_S_fsys_syncfs
		(trivfs_control_t fsys, mach_port_t reply, mach_msg_type_name_t replyPoly, int wait, int do_children);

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

	trivfs_control_t fsys;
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
		fsys = trivfs_begin_using_control_payload(In0P->Head.msgh_protected_payload);
	else
		fsys = trivfs_begin_using_control(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_fsys_syncfs(fsys, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->wait, In0P->do_children);
	trivfs_end_using_control(fsys);
}

/* Default implementation of trivfs_S_fsys_syncfs */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_syncfs
(
	trivfs_control_t fsys,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	int wait,
	int do_children
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_set_options */
mig_internal void _Xfsys_set_options
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_long_t optionsType;
		union {
			char options[2048];
			char *optionsP;
		};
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
	Request *In1P;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_fsys_set_options
		(trivfs_control_t fsys, mach_port_t reply, mach_msg_type_name_t replyPoly, const_data_t options, mach_msg_type_number_t optionsCnt, int do_children);

#if	TypeCheck
	boolean_t msgh_simple = msgh_simple;
#endif	/* TypeCheck */

	unsigned int msgh_size;
	unsigned int msgh_size_delta;

	const mach_msg_type_t do_childrenCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_INTEGER_32,
		.msgt_size =		32,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_control_t fsys;
	mach_port_t reply;

#if	TypeCheck
	msgh_size = In0P->Head.msgh_size;
	msgh_simple = !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX);
	if (mig_unlikely ((msgh_size < 56)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely ((In0P->optionsType.msgtl_header.msgt_longform != TRUE) ||
	    (In0P->optionsType.msgtl_name != MACH_MSG_TYPE_CHAR) ||
	    (In0P->optionsType.msgtl_size != 8)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	msgh_size_delta = (In0P->optionsType.msgtl_header.msgt_inline) ? (In0P->optionsType.msgtl_number + 7) & ~7 : sizeof(char *);
#if	TypeCheck
	if (mig_unlikely (msgh_size != 56 + msgh_size_delta))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	In1P = (Request *) ((char *) In0P + msgh_size_delta - 2048);

#if	TypeCheck
	if (BAD_TYPECHECK(&In1P->do_childrenType, &do_childrenCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		fsys = trivfs_begin_using_control_payload(In0P->Head.msgh_protected_payload);
	else
		fsys = trivfs_begin_using_control(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_fsys_set_options(fsys, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), (In0P->optionsType.msgtl_header.msgt_inline) ? In0P->options : In0P->optionsP, In0P->optionsType.msgtl_number, In1P->do_children);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In0P->optionsType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In0P->optionsP,  In0P->optionsType.msgtl_number);
	trivfs_end_using_control(fsys);
}

/* Default implementation of trivfs_S_fsys_set_options */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_set_options
(
	trivfs_control_t fsys,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	const_data_t options,
	mach_msg_type_number_t optionsCnt,
	int do_children
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_getpriv */
mig_internal void _Xfsys_getpriv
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
		mach_msg_type_t host_privType;
		mach_port_name_inlined_t host_priv;
		mach_msg_type_t device_masterType;
		mach_port_name_inlined_t device_master;
		mach_msg_type_t fstaskType;
		mach_port_name_inlined_t fstask;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_fsys_getpriv
		(trivfs_control_t fsys, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t *host_priv, mach_msg_type_name_t *host_privPoly, mach_port_t *device_master, mach_msg_type_name_t *device_masterPoly, mach_port_t *fstask, mach_msg_type_name_t *fstaskPoly);

	boolean_t msgh_simple = msgh_simple;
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

	trivfs_control_t fsys;
	mach_port_t reply;
	mach_msg_type_name_t host_privPoly;
	mach_msg_type_name_t device_masterPoly;
	mach_msg_type_name_t fstaskPoly;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		fsys = trivfs_begin_using_control_payload(In0P->Head.msgh_protected_payload);
	else
		fsys = trivfs_begin_using_control(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_fsys_getpriv(fsys, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &OutP->host_priv.name, &host_privPoly, &OutP->device_master.name, &device_masterPoly, &OutP->fstask.name, &fstaskPoly);
	trivfs_end_using_control(fsys);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;
	OutP->Head.msgh_size = 96;

	OutP->host_privType = host_privType;

	if (MACH_MSG_TYPE_PORT_ANY(host_privPoly))
		msgh_simple = FALSE;

	OutP->host_privType.msgt_name = host_privPoly;

	OutP->device_masterType = device_masterType;

	if (MACH_MSG_TYPE_PORT_ANY(device_masterPoly))
		msgh_simple = FALSE;

	OutP->device_masterType.msgt_name = device_masterPoly;

	OutP->fstaskType = fstaskType;

	if (MACH_MSG_TYPE_PORT_ANY(fstaskPoly))
		msgh_simple = FALSE;

	OutP->fstaskType.msgt_name = fstaskPoly;

	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
}

/* Default implementation of trivfs_S_fsys_getpriv */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_getpriv
(
	trivfs_control_t fsys,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t *host_priv,
	mach_msg_type_name_t *host_privPoly,
	mach_port_t *device_master,
	mach_msg_type_name_t *device_masterPoly,
	mach_port_t *fstask,
	mach_msg_type_name_t *fstaskPoly
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_init */
mig_internal void _Xfsys_init
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t proc_serverType;
		mach_port_name_inlined_t proc_server;
		mach_msg_type_t auth_handleType;
		mach_port_name_inlined_t auth_handle;
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_fsys_init
		(trivfs_control_t fsys, mach_port_t reply_port, mach_msg_type_name_t reply_portPoly, mach_port_t proc_server, auth_t auth_handle);

	const mach_msg_type_t proc_serverCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	const mach_msg_type_t auth_handleCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	trivfs_control_t fsys;
	mach_port_t reply_port;
	auth_t auth_handle;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 64) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->proc_serverType, &proc_serverCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->auth_handleType, &auth_handleCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		fsys = trivfs_begin_using_control_payload(In0P->Head.msgh_protected_payload);
	else
		fsys = trivfs_begin_using_control(In0P->Head.msgh_request_port);

	reply_port = In0P->Head.msgh_reply_port;

	auth_handle = In0P->auth_handle.name;

	OutP->RetCode = trivfs_S_fsys_init(fsys, reply_port, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->proc_server.name, auth_handle);
	trivfs_end_using_control(fsys);
}

/* Default implementation of trivfs_S_fsys_init */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_init
(
	trivfs_control_t fsys,
	mach_port_t reply_port,
	mach_msg_type_name_t reply_portPoly,
	mach_port_t proc_server,
	auth_t auth_handle
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_forward */
mig_internal void _Xfsys_forward
	(mach_msg_header_t *InHeadP, mach_msg_header_t *OutHeadP)
{
	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t requestorType;
		mach_port_name_inlined_t requestor;
		mach_msg_type_long_t argvType;
		union {
			char argv[2048];
			char *argvP;
		};
	} Request;

	typedef struct {
		mach_msg_header_t Head;
		mach_msg_type_t RetCodeType;
		kern_return_t RetCode;
		char RetCodePad[4];
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_fsys_forward
		(mach_port_t server, mach_port_t reply, mach_msg_type_name_t replyPoly, mach_port_t requestor, const_data_t argv, mach_msg_type_number_t argvCnt);

	unsigned int msgh_size;

	const mach_msg_type_t requestorCheck = {
		.msgt_name =		(unsigned char) MACH_MSG_TYPE_PORT_SEND,
		.msgt_size =		64,
		.msgt_number =		1,
		.msgt_inline =		TRUE,
		.msgt_longform =		FALSE,
		.msgt_deallocate =		FALSE,
		.msgt_unused =		0
	};

	mach_port_t server;
	mach_port_t reply;

#if	TypeCheck
	msgh_size = In0P->Head.msgh_size;
	if (mig_unlikely ((msgh_size < 56) ||
	    !(In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (BAD_TYPECHECK(&In0P->requestorType, &requestorCheck))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely ((In0P->argvType.msgtl_header.msgt_longform != TRUE) ||
	    (In0P->argvType.msgtl_name != MACH_MSG_TYPE_CHAR) ||
	    (In0P->argvType.msgtl_size != 8)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

#if	TypeCheck
	if (mig_unlikely (msgh_size != 56 + ((In0P->argvType.msgtl_header.msgt_inline) ? (In0P->argvType.msgtl_number + 7) & ~7 : sizeof(char *))))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		server = ports_payload_get_name(In0P->Head.msgh_protected_payload);
	else
		server = In0P->Head.msgh_request_port;
	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_fsys_forward(server, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), In0P->requestor.name, (In0P->argvType.msgtl_header.msgt_inline) ? In0P->argv : In0P->argvP, In0P->argvType.msgtl_number);
	if (OutP->RetCode == KERN_SUCCESS)
		if (!In0P->argvType.msgtl_header.msgt_inline)
			__mig_deallocate((vm_offset_t) In0P->argvP,  In0P->argvType.msgtl_number);
}

/* Default implementation of trivfs_S_fsys_forward */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_forward
(
	mach_port_t server,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	mach_port_t requestor,
	const_data_t argv,
	mach_msg_type_number_t argvCnt
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_get_options */
mig_internal void _Xfsys_get_options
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
	mig_external kern_return_t trivfs_S_fsys_get_options
		(trivfs_control_t server, mach_port_t reply, mach_msg_type_name_t replyPoly, data_t *options, mach_msg_type_number_t *optionsCnt);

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

	trivfs_control_t server;
	mach_port_t reply;
	mach_msg_type_number_t optionsCnt;

	char *optionsP;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		server = trivfs_begin_using_control_payload(In0P->Head.msgh_protected_payload);
	else
		server = trivfs_begin_using_control(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	optionsP = OutP->options;
	optionsCnt = 2048;

	OutP->RetCode = trivfs_S_fsys_get_options(server, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &optionsP, &optionsCnt);
	trivfs_end_using_control(server);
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

/* Default implementation of trivfs_S_fsys_get_options */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_get_options
(
	trivfs_control_t server,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	data_t *options,
	mach_msg_type_number_t *optionsCnt
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_get_children */
mig_internal void _Xfsys_get_children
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
		mach_msg_type_long_t namesType;
		union {
			char names[2048];
			char *namesP;
		};
		mach_msg_type_long_t controlsType;
		union {
			mach_port_name_inlined_t controls[256];
			mach_port_t *controlsP;
		};
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_fsys_get_children
		(trivfs_control_t server, mach_port_t reply, mach_msg_type_name_t replyPoly, data_t *names, mach_msg_type_number_t *namesCnt, portarray_t *controls, mach_msg_type_name_t *controlsPoly, mach_msg_type_number_t *controlsCnt);

	boolean_t msgh_simple = msgh_simple;
	unsigned int msgh_size;
	unsigned int msgh_size_delta;

	const mach_msg_type_long_t namesType = {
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

	const mach_msg_type_long_t controlsType = {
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

	trivfs_control_t server;
	mach_port_t reply;
	mach_msg_type_number_t namesCnt;
	mach_port_t controls[256];
	mach_msg_type_name_t controlsPoly;
	mach_msg_type_number_t controlsCnt;

	char *namesP;
	mach_port_t *controlsP;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		server = trivfs_begin_using_control_payload(In0P->Head.msgh_protected_payload);
	else
		server = trivfs_begin_using_control(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	namesP = OutP->names;
	namesCnt = 2048;

	controlsP = controls;
	controlsCnt = 256;

	OutP->RetCode = trivfs_S_fsys_get_children(server, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), &namesP, &namesCnt, &controlsP, &controlsPoly, &controlsCnt);
	trivfs_end_using_control(server);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	msgh_simple = TRUE;

	OutP->namesType = namesType;
	if (namesP != OutP->names) {
		OutP->namesType.msgtl_header.msgt_inline = FALSE;
		OutP->namesP = namesP;
		msgh_simple = FALSE;
	}

	OutP->namesType.msgtl_number = namesCnt;
	msgh_size_delta = (OutP->namesType.msgtl_header.msgt_inline) ? (namesCnt + 7) & ~7 : sizeof(char *);
	msgh_size = 64 + msgh_size_delta;
	OutP = (Reply *) ((char *) OutP + msgh_size_delta - 2048);

	OutP->controlsType = controlsType;

	if (controlsP != controls) {
		OutP->controlsType.msgtl_header.msgt_inline = FALSE;
		OutP->controlsType.msgtl_header.msgt_size = 32;
		OutP->controlsP = controlsP;
		msgh_simple = FALSE;
	}
	else {
		if (controlsCnt) {
			/* Copy array of mach_port_name_t into mach_port_name_inlined_t. */
			mach_msg_type_number_t i;
			for(i = 0; i < controlsCnt; i++) {
				/* Clear the whole message with zeros. */
				OutP->controls[i].kernel_port_do_not_use = 0;
				OutP->controls[i].name = controls[i];
			}
		}
	}

	if (MACH_MSG_TYPE_PORT_ANY(controlsPoly))
		msgh_simple = FALSE;

	OutP->controlsType.msgtl_name = controlsPoly;

	OutP->controlsType.msgtl_number = controlsCnt;
	msgh_size += (OutP->controlsType.msgtl_header.msgt_inline) ? 8 * controlsCnt : sizeof(mach_port_t *);

	OutP = (Reply *) OutHeadP;
	if (!msgh_simple)
		OutP->Head.msgh_bits |= MACH_MSGH_BITS_COMPLEX;
	OutP->Head.msgh_size = msgh_size;
}

/* Default implementation of trivfs_S_fsys_get_children */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_get_children
(
	trivfs_control_t server,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	data_t *names,
	mach_msg_type_number_t *namesCnt,
	portarray_t *controls,
	mach_msg_type_name_t *controlsPoly,
	mach_msg_type_number_t *controlsCnt
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

/* Routine fsys_get_source */
mig_internal void _Xfsys_get_source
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
		mach_msg_type_t sourceType;
		string_t source;
	} Reply;

	Request *In0P = (Request *) InHeadP;
	Reply *OutP = (Reply *) OutHeadP;
	mig_external kern_return_t trivfs_S_fsys_get_source
		(trivfs_control_t server, mach_port_t reply, mach_msg_type_name_t replyPoly, string_t source);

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

	trivfs_control_t server;
	mach_port_t reply;

#if	TypeCheck
	if (mig_unlikely ((In0P->Head.msgh_size != 32) ||
	    (In0P->Head.msgh_bits & MACH_MSGH_BITS_COMPLEX)))
		{ OutP->RetCode = MIG_BAD_ARGUMENTS; return; }
#endif	/* TypeCheck */

	if (MACH_MSGH_BITS_LOCAL (In0P->Head.msgh_bits) == MACH_MSG_TYPE_PROTECTED_PAYLOAD)
		server = trivfs_begin_using_control_payload(In0P->Head.msgh_protected_payload);
	else
		server = trivfs_begin_using_control(In0P->Head.msgh_request_port);

	reply = In0P->Head.msgh_reply_port;

	OutP->RetCode = trivfs_S_fsys_get_source(server, reply, MACH_MSGH_BITS_REPLY(In0P->Head.msgh_bits), OutP->source);
	trivfs_end_using_control(server);
	if (OutP->RetCode != KERN_SUCCESS)
		return;

	OutP->Head.msgh_size = 1080;

	OutP->sourceType = sourceType;
}

/* Default implementation of trivfs_S_fsys_get_source */
#ifdef	MIG_EOPNOTSUPP
kern_return_t __attribute__ ((weak))
trivfs_S_fsys_get_source
(
	trivfs_control_t server,
	mach_port_t reply,
	mach_msg_type_name_t replyPoly,
	string_t source
) { return MIG_EOPNOTSUPP; }
#endif	/* MIG_EOPNOTSUPP */

mig_routine_t trivfs_fsys_server_routines[] = {
		_Xfsys_startup,
		_Xfsys_goaway,
		_Xfsys_getroot,
		_Xfsys_getfile,
		_Xfsys_syncfs,
		_Xfsys_set_options,
		_Xfsys_getpriv,
		_Xfsys_init,
		_Xfsys_forward,
		_Xfsys_get_options,
		_Xfsys_get_children,
		_Xfsys_get_source,
};

mig_external boolean_t trivfs_fsys_server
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

	if ((InP->msgh_id > 22011) || (InP->msgh_id < 22000) ||
	    ((routine = trivfs_fsys_server_routines[InP->msgh_id - 22000]) == 0)) {
		OutP->RetCode = MIG_BAD_ID;
		return FALSE;
	}
	(*routine) (InP, &OutP->Head);
	return TRUE;
}

