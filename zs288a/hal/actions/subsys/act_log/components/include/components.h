
#ifndef __COMPONENTS_H__
#define __COMPONENTS_H__

#include "actdbg_compiler.h"
#include "actdbg_def.h"
#include "actdbg_osal.h"


#include "actdbg_backend.h"
#include "actdbg_storage_port.h"
#include "actdbg_stream_port.h"
#include "actdbg_block_stream_port.h"

#ifdef CONFIG_ACTDUMP
#include "actdump.h"
#endif

#ifdef CONFIG_ACTLOG2
#include "actlog_frontend.h"
#include "actlog_register.h"
#include "actlog_util.h"
#include "actlog.h"
#endif

#ifdef CONFIG_ACTTRACE
#include "acttrace_frontend.h"
#include "acttrace.h"
#endif 

#include "actdbg_operation.h"

#include "actdbg_cbor.h"
#include "actdbg_compact_help.h"
#include "actdbg_serializer_helper.h"

#include "actdbg_crc.h"

#include "easyflash.h"
#include "ef_cfg.h"
#include "ef_def.h"

#include "actdbg_fastlz.h"
#include "actdbg_ringbuf.h"

#endif