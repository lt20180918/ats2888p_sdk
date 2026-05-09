if(CONFIG_ACTDBG_OSAL_FREERTOS)
    # actdbg for freertos

    set_property(GLOBAL PROPERTY CSTD gnu11)
    set(CONFIG_ACTDBG_OSAL "freertos")
	
    set(ACTLOG_CMAKE_FILE "${CMAKE_CURRENT_LIST_DIR}/actdbg.cmake")

    if(NOT EXISTS ${ACTLOG_CMAKE_FILE})
        message(FATAL_ERROR "The actdbg.cmake file (${ACTLOG_CMAKE_FILE}) does not exist.")
    endif()	
	
	include (${ACTLOG_CMAKE_FILE})
	
    if(NOT DEFINED actdbg_srcs)
        message(FATAL_ERROR "actdbg_srcs is not defined after including actdbg.cmake.")
    endif()

    if(NOT DEFINED actdbg_incs)
        message(FATAL_ERROR "actdbg_incs is not defined after including actdbg.cmake.")
    endif()
	
    add_library(
        ACT::actdbg INTERFACE IMPORTED GLOBAL
    )	
	
    target_sources(
        ACT::actdbg
        INTERFACE
            "${actdbg_srcs}"
    )

    target_include_directories(
        ACT::actdbg
        INTERFACE
            "${actdbg_incs}"
    )
	
    target_link_libraries(
        ACT::actdbg
        INTERFACE
            ACT::compiler::mcu_port
    )
endif()
