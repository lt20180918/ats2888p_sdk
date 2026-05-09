# SPDX-License-Identifier: Apache-2.0


target_include_directories(app PRIVATE
	coremark
	dhrystones
	misc
)
FILE(GLOB coremark_sources coremark/*.c) 
FILE(GLOB dhrystones_sources dhrystones/*.c)
FILE(GLOB misc_sources misc/*.c) 

target_sources(app PRIVATE ${coremark_sources} ${dhrystones_sources}  ${misc_sources}) 
