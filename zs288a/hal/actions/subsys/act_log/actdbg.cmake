list(APPEND actdbg_incs
    ${CMAKE_CURRENT_LIST_DIR}/components
    ${CMAKE_CURRENT_LIST_DIR}/components/include
    ${CMAKE_CURRENT_LIST_DIR}/components/include/backend
    ${CMAKE_CURRENT_LIST_DIR}/components/include/frontend
    ${CMAKE_CURRENT_LIST_DIR}/components/include/frontend/actdump
    ${CMAKE_CURRENT_LIST_DIR}/components/include/frontend/actlog
    ${CMAKE_CURRENT_LIST_DIR}/components/include/frontend/acttrace
#    ${CMAKE_CURRENT_LIST_DIR}/components/include/transfer
    ${CMAKE_CURRENT_LIST_DIR}/components/include/utils
    ${CMAKE_CURRENT_LIST_DIR}/components/include/utils/compact
    ${CMAKE_CURRENT_LIST_DIR}/components/include/utils/crc
    ${CMAKE_CURRENT_LIST_DIR}/components/include/utils/easyflash
    ${CMAKE_CURRENT_LIST_DIR}/components/include/utils/fastlz
    ${CMAKE_CURRENT_LIST_DIR}/components/include/utils/ringbuf

)

list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/backend/actdbg_backend.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/backend/actdbg_output_binary.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/backend/actdbg_output_file.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/backend/actdbg_output_flow.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/backend/actdbg_output_block.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/backend/output_port/actdbg_storage_port.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/backend/output_port/actdbg_stream_port.c)

list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/utils/compact/actdbg_compact_cbor.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/utils/compact/actdbg_compact_log_serializer.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/utils/compact/actdbg_serializer_helper.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/utils/fastlz/actdbg_fastlz.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/utils/easyflash/ef_log.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/utils/easyflash/ef_port.c)
list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/utils/ringbuf/actdbg_ringbuf.c)


list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/transfer/actdbg_operation.c)

list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/frontend/actdbg_frontend_common.c)
if(CONFIG_ACTLOG2)
    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/frontend/actlog/actlog.c)
    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/frontend/actlog/actlog_frontend.c)
    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/frontend/actlog/actlog_module_filter.c)
    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/frontend/actlog/actlog_operation.c)
endif()

if(CONFIG_ACTDUMP)
    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/frontend/actdump/actdump.c)
    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/frontend/actdump/actdump_operation.c)
    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/utils/crc/actdbg_crc.c)
endif()

if(CONFIG_ACTTRACE)
    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/frontend/acttrace/acttrace.c)
    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/frontend/acttrace/acttrace_frontend.c)
    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/components/frontend/acttrace/acttrace_operation.c)
endif()

if(DEFINED CONFIG_ACTDBG_OSAL)
    if("${CONFIG_ACTDBG_OSAL}" STREQUAL "zephyr")
        list(APPEND actdbg_incs ${CMAKE_CURRENT_LIST_DIR}/port/zephyr)
        list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/zephyr/common/actdbg_osal_zephyr.c)
        if (CONFIG_ACTDBG_DEBUG_SHELL)
            list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/zephyr/common/actdbg_shell_zephyr.c)
        endif() 
		if(CONFIG_ACTTRACE)
		    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/zephyr/common/actdbg_trace_zephyr.c)
		endif()
        if(CONFIG_ACTDBG_REF)
            list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/zephyr/common/actdbg_storage_zephyr.c)
            list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/zephyr/common/actdbg_uart_zephyr.c)

            if(CONFIG_ACTLOG_TEST)
                list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/demo/actlog_test.c)
            endif()
            if(CONFIG_ACTDUMP_TEST)
                list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/demo/actdump_test.c)
            endif()    
            if(CONFIG_ACTTRACE_TEST)
                list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/demo/acttrace_test.c)
            endif()  
	    if(CONFIG_ACTDBG_CRASH_DUMP)
	    	list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/demo/actdbg_crash_dump.c)
	    endif()  	
        endif()
    endif()

    if("${CONFIG_ACTDBG_OSAL}" STREQUAL "freertos")
        list(APPEND actdbg_incs ${CMAKE_CURRENT_LIST_DIR}/port/freertos)
        list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/freertos/common/actdbg_osal_freertos.c)
        if (CONFIG_ACTDBG_DEBUG_SHELL)
            list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/freertos/common/actdbg_shell_freertos.c)
        endif() 
		if(CONFIG_ACTTRACE)
		    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/freertos/common/actdbg_trace_freertos.c)
		endif()		
		if(CONFIG_ACTDUMP)
		    list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/freertos/common/actdbg_dump_freertos.c)
		endif()
		
        if(CONFIG_ACTDBG_REF)
            list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/freertos/common/actdbg_storage_freertos.c)
            list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/port/freertos/common/actdbg_uart_freertos.c)

            if(CONFIG_ACTLOG_TEST)
                list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/demo_freertos/actlog_test.c)
            endif()
            if(CONFIG_ACTDUMP_TEST)
                list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/demo_freertos/actdump_test.c)
            endif()    
            if(CONFIG_ACTTRACE_TEST)
                list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/demo_freertos/acttrace_test.c)
            endif()  
	    if(CONFIG_ACTDBG_CRASH_DUMP)
	    	list(APPEND actdbg_srcs ${CMAKE_CURRENT_LIST_DIR}/demo_freertos/actdbg_crash_dump.c)
	    endif()  	
        endif()		
    endif()
endif()







