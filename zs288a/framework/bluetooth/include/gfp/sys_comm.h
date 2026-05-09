/*!
 * \file	  sys_comm.h
 * \brief	  System interface
 * \details   
 * \author	  
 * \date	  
 * \copyright Actions
 */

#ifndef _SYS_COMM_H
#define _SYS_COMM_H


#include <gfp/types.h>

/*!
 * \brief Loop buffer structure
 */
typedef struct
{
	uint8_t*  data_buf;
	uint16_t  buf_size;
	uint16_t  data_count;
	uint16_t  read_pos;
	uint16_t  write_pos;
	
} loop_buffer_t;

/*!
 * \brief Loop buffer write data
 * \n  Return the actual write data length
 */
u32_t bt_loop_buffer_write(loop_buffer_t* loop_buf, void* data, u32_t size);


/*!
 * \brief Loop buffer read data
 * \n  Return the actual read data length
 */
u32_t bt_loop_buffer_read(loop_buffer_t* loop_buf, void* data, u32_t size);


char *bt_myitoa(int num,char *str,int radix);

int print_hex_comm(const char* prefix, const void* data, unsigned int size);

#endif	// _SYS_COMM_H


