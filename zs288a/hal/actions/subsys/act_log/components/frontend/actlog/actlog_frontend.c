/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "actlog_frontend.h"
#ifndef CONFIG_ACTDBG_OSAL_FREERTOS
#include <zephyr/linker/utils.h>
#endif

extern bool actdbg_panic;
static uint8_t log_line_buf[CONFIG_ACTLOG_LINEBUF_SIZE];

static uint32_t act_log_check_fmt_string_is_valid(va_list args, const char *fmt, uint8_t *arg_num)
{
    int i, j, parse_end;
    //const char *ptr;
	int parse_arg_num = 0;

    if(!arg_num){
        return true;
    }

    for (i = 0; fmt[i] != '\0'; i++) {
        if (fmt[i] != '%') {
            continue;
        }

        if (fmt[i + 1] == '%') {
            continue;
        }

		parse_arg_num++;

        j = i + 1;
        parse_end = false;
        while(fmt[j] != '\0' && !parse_end){
            switch(fmt[j]){
                case 's':
                case 'x':
                case 'd':
                case 'p':
                case 'u':
                case 'c':
                case 'i':
                case 'X':
                if ((fmt[j - 1] == '%' || (fmt[j - 1] >= '0' && fmt[j - 1] <= '9'))){
                    //ptr = (const char *)va_arg(args, uint32_t);
                    parse_end = true;
                }
                break;

                default:
                    return false;
            }
            j++;
        }
    }

	if(parse_arg_num == 0){
		*arg_num = 0;
	}

    return true;
}

static uint32_t log_hex_dump_data(const char *data, int length, char *log_buffer, uint32_t buffer_size)
{
    int index = 0;
    uint32_t curr_index;

    curr_index = 0;
    for (index = 0; (index < length) && (index < buffer_size / 3); index++) {

        curr_index += CONFIG_ACTDBG_SNPRINTK(&log_buffer[curr_index], (buffer_size - curr_index), "%02X", (uint8_t)(data[index]));

        if (index + 1 != length) {
            curr_index += CONFIG_ACTDBG_SNPRINTK(&log_buffer[curr_index], (buffer_size - curr_index), " ");
        }

    }
    if (0 != index) {
        if (curr_index >= buffer_size - 2) {
            log_buffer[buffer_size - 2] = '\n';
            log_buffer[buffer_size - 1] = '\0';
            curr_index = buffer_size;
        } else {
            log_buffer[curr_index++] = '\n';
            log_buffer[curr_index++] = '\0';
        }
    }
    return curr_index;
}

static uint32_t  log_nano_dump_data(const char *fmt, int arg_num, uint32_t *arg_value, char *log_buffer, uint32_t buffer_size)
{
    int32_t index = 0;

    switch (arg_num) {
        case 0:
            index = strlen(fmt);
            if (index > buffer_size) {
                index = buffer_size;
            }
            strncpy(log_buffer, fmt, index);
            break;
        case 1:
            index = CONFIG_ACTDBG_SNPRINTK(log_buffer, buffer_size, fmt, arg_value[0]);
            break;
        case 2:
            index = CONFIG_ACTDBG_SNPRINTK(log_buffer, buffer_size, fmt, arg_value[0], arg_value[1]);
            break;
        case 3:
            index = CONFIG_ACTDBG_SNPRINTK(log_buffer, buffer_size, fmt, arg_value[0], arg_value[1], arg_value[2]);
            break;
        case 4:
            index = CONFIG_ACTDBG_SNPRINTK(log_buffer, buffer_size, fmt, arg_value[0], arg_value[1], arg_value[2], arg_value[3]);
            break;
        case 5:
            index = CONFIG_ACTDBG_SNPRINTK(log_buffer, buffer_size, fmt, arg_value[0], arg_value[1], arg_value[2], arg_value[3], arg_value[4]);
            break;
        case 6:
            index = CONFIG_ACTDBG_SNPRINTK(log_buffer, buffer_size, fmt, arg_value[0], arg_value[1], arg_value[2], arg_value[3], arg_value[4], \
                arg_value[5]);
        case 7:
            index = CONFIG_ACTDBG_SNPRINTK(log_buffer, buffer_size, fmt, arg_value[0], arg_value[1], arg_value[2], arg_value[3], arg_value[4], \
                arg_value[5], arg_value[6]);
        case 8:
            index = CONFIG_ACTDBG_SNPRINTK(log_buffer, buffer_size, fmt, arg_value[0], arg_value[1], arg_value[2], arg_value[3], arg_value[4], \
                arg_value[5], arg_value[6], arg_value[7]);
        case 9:
            index = CONFIG_ACTDBG_SNPRINTK(log_buffer, buffer_size, fmt, arg_value[0], arg_value[1], arg_value[2], arg_value[3], arg_value[4], \
                arg_value[5], arg_value[6], arg_value[7], arg_value[8]);
        case 10:
            index = CONFIG_ACTDBG_SNPRINTK(log_buffer, buffer_size, fmt, arg_value[0], arg_value[1], arg_value[2], arg_value[3], arg_value[4], \
                arg_value[5], arg_value[6], arg_value[7], arg_value[8], arg_value[9]);

            break;
        default:
            break;
    }

    if (index < 0) {
        index = 0;
    }

    if (index >= (buffer_size - 3)) {
		log_buffer[buffer_size - 3] = '\r';
        log_buffer[buffer_size - 2] = '\n';
        log_buffer[buffer_size - 1] = '\0';
        index = buffer_size;
    } else {
		log_buffer[index++] = '\r';
        log_buffer[index++] = '\n';
        log_buffer[index++] = '\0';
    }

    return index;
}

ACTDBG_WEAK uint32_t actlog_get_datetime(uint8_t *buf, int len)
{
	return 0;
}

static uint32_t process_log_linebuf(log_message_t *log_msg, char *log_buffer, uint32_t buffer_size)
{
    uint32_t curr_index;

    curr_index = 0;
#if defined(CONFIG_ACTLOG_SHOW_RTC)
	curr_index += actlog_get_datetime(&log_buffer[curr_index], buffer_size);
#endif

#if defined(CONFIG_ACTLOG_SHOW_TIMESTAMP)
    curr_index += CONFIG_ACTDBG_SNPRINTK(&log_buffer[curr_index], buffer_size, "[%u]", log_msg->normal.timestamp);
#endif

#if !defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT) || defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT_FILTER)
    curr_index += CONFIG_ACTDBG_SNPRINTK(&log_buffer[curr_index], buffer_size, "[%s]", actlog_source_name_get(log_msg->normal.id));
#endif

#if !defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT)
    curr_index += CONFIG_ACTDBG_SNPRINTK(&log_buffer[curr_index], buffer_size, "[%c]", act_loglevel_info[log_msg->normal.level]);
#endif

#if defined(CONFIG_ACTLOG_SHOW_FUNCTION)
    curr_index += CONFIG_ACTDBG_SNPRINTK(&log_buffer[curr_index], buffer_size, "[%s]", log_msg->normal.func_name);
#endif

#if !defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT)
    curr_index += CONFIG_ACTDBG_SNPRINTK(&log_buffer[curr_index], buffer_size, "[%d]", log_msg->normal.line_number);
#endif

#if defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT)
    curr_index += CONFIG_ACTDBG_SNPRINTK(&log_buffer[curr_index], buffer_size, "[cpt]");
#endif

    curr_index += CONFIG_ACTDBG_SNPRINTK(&log_buffer[curr_index], buffer_size, ": ");

    if(log_msg->normal.type == ACTLOG_MSG_LOG){
        curr_index += CONFIG_ACTDBG_SNPRINTK(&log_buffer[curr_index], (buffer_size - curr_index),
                               "%s\n", log_msg->normal.fmt_data);
    }else if(log_msg->normal.type == ACTLOG_MSG_HEXDUMP){
        curr_index += log_hex_dump_data(log_msg->hex.data, log_msg->hex.data_len, &log_buffer[curr_index], (buffer_size - curr_index));

    }else if(log_msg->normal.type == ACTLOG_MSG_NANO_LOG){
        curr_index += log_nano_dump_data(log_msg->nano.fmt, log_msg->nano.arg_num, log_msg->nano.arg_value, \
            &log_buffer[curr_index], (buffer_size - curr_index));
    }

    if (curr_index >= CONFIG_ACTLOG_LINEBUF_SIZE) {
        CONFIG_ACTDBG_PRINTK("[warn] Linebuf overlay, check Linebuf configure\n");
        return CONFIG_ACTLOG_LINEBUF_SIZE;
    }
    return curr_index;
}

static void process_log_message(actdbg_backend_t *handle, log_message_t *log_msg)
{
    uint32_t log_line_cnt;

    log_line_cnt = process_log_linebuf(log_msg, (char*)log_line_buf, sizeof(log_line_buf));

    actdbg_backend_sync(handle, log_line_buf, log_line_cnt);
}

static void actlog_normal(uint8_t module_id, uint8_t level, const char *func, uint16_t line,  const char *fmt, va_list args)
{
	int strlen;
	int buf_size;

	normal_log_message_t normal;

	memset(&normal, 0, sizeof(normal));

    normal.type = ACTLOG_MSG_LOG;
    normal.id = module_id;
    normal.level = level;
    normal.line_number = line;

#if defined(CONFIG_ACTLOG_SHOW_FUNCTION)
    normal.func_name = func;
#endif

#if defined(CONFIG_ACTLOG_SHOW_TIMESTAMP)
    normal.timestamp = actdbg_osal_uptime_get_32();
#endif

    strlen = CONFIG_ACTDBG_VSNPRINTK(normal.fmt_data, CONFIG_ACTLOG_FMT_DATA_SIZE, fmt, args);

	buf_size = sizeof(normal.fmt_data);
    if (strlen >= (buf_size - 3)) {
		normal.fmt_data[buf_size - 3] = '\r';
        normal.fmt_data[buf_size - 2] = '\n';
        normal.fmt_data[buf_size - 1] = '\0';
		strlen = buf_size;
    } else if(strlen > 0){
		normal.fmt_data[strlen++] = '\r';
        normal.fmt_data[strlen++] = '\n';
        normal.fmt_data[strlen++] = '\0';

		normal.str_len = strlen;

	    actlog_put_data(&normal, sizeof(log_message_head_t) + strlen);

    }
}

static void actlog_nano(uint8_t module_id, uint8_t level, const char *func, uint16_t line, uint8_t arg_num, const char *fmt, va_list args)
{
    uint8_t i;

    nano_log_message_t nano;

    memset(&nano, 0, sizeof(nano_log_message_t));

    nano.type = ACTLOG_MSG_NANO_LOG;
    nano.id = module_id;
    nano.level = level;
    nano.line_number = line;

#if defined(CONFIG_ACTLOG_SHOW_FUNCTION)
    nano.func_name = func;
#endif

#if defined(CONFIG_ACTLOG_SHOW_TIMESTAMP)
    nano.timestamp = actdbg_osal_uptime_get_32();
#endif
    nano.fmt = fmt;
    nano.arg_num = arg_num;

    for(i = 0; i < arg_num; i++){
        nano.arg_value[i] = va_arg(args, uint32_t);
    }

    actlog_put_data(&nano, sizeof(log_message_head_t) + ((arg_num + 1) * sizeof(uint32_t)));
}

static void actlog_hexdump(uint8_t module_id, uint8_t level, const char *func, uint16_t line,  const char *data, size_t size)
{
	hexdump_log_message_head_t hexdump;

	memset(&hexdump, 0, sizeof(hexdump_log_message_head_t));

    hexdump.type = ACTLOG_MSG_HEXDUMP;
    hexdump.id = module_id;
    hexdump.level = level;
    hexdump.line_number = line;

#if defined(CONFIG_ACTLOG_SHOW_FUNCTION)
    hexdump.func_name = func;
#endif

#if defined(CONFIG_ACTLOG_SHOW_TIMESTAMP)
    hexdump.timestamp = actdbg_osal_uptime_get_32();
#endif

    size = ACTDBG_MIN(size, (CONFIG_ACTLOG_FMT_DATA_SIZE + 1));

    hexdump.data_len = size;

	actlog_put_data_no_copy(&hexdump, sizeof(log_message_head_t), (void *)data, size);

    return;
}

#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
void actlog_printk(uint32_t pack_data, const char *func,  const char *fmt, ...)
#else
void actlog_printk(uint32_t pack_data, const char *fmt, ...)
#endif
{
    actlog_pack_data log_data;
    log_data.data = pack_data;

    va_list args;
	va_start(args, fmt);
    if(actlog_check_filter(log_data.bit_data.id, log_data.bit_data.level)){
        return;
    }

	if(!actlog_inst.task_ready){
		CONFIG_ACTDBG_PRINTK("[%s][%c][%d*]:", actlog_source_name_get(log_data.bit_data.id),  act_loglevel_info[log_data.bit_data.level], log_data.bit_data.line);
		CONFIG_ACTDBG_VPRINTK(fmt, args);
		CONFIG_ACTDBG_PRINTK("\r\n");
        return;
	}

#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
    actlog_normal(log_data.bit_data.id, log_data.bit_data.level, func, log_data.bit_data.line, fmt, args);
#else
    actlog_normal(log_data.bit_data.id, log_data.bit_data.level, NULL, log_data.bit_data.line, fmt, args);
#endif
    va_end(args);
}


#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
void actlog_printk_nano(uint32_t pack_data, const char *func, const char *fmt, ...)
#else
void actlog_printk_nano(uint32_t pack_data, const char *fmt, ...)
#endif
{
    actlog_pack_data log_data;
    log_data.data = pack_data;
	uint8_t arg_num;

    va_list args;
    va_start(args, fmt);

    if(actlog_check_filter(log_data.bit_data.id, log_data.bit_data.level)){
        return;
    }

	if(!actlog_inst.task_ready){
		CONFIG_ACTDBG_PRINTK("[%s][%c][%d*]:", actlog_source_name_get(log_data.bit_data.id),  act_loglevel_info[log_data.bit_data.level], log_data.bit_data.line);
		CONFIG_ACTDBG_VPRINTK(fmt, args);
		CONFIG_ACTDBG_PRINTK("\r\n");
        return;
	}

	arg_num = log_data.bit_data.arg_num;

    if (arg_num > MAX_NANO_ARG_NUM || !act_log_check_fmt_string_is_valid(args, fmt, &arg_num)){
#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
		actlog_normal(log_data.bit_data.id, log_data.bit_data.level, func, log_data.bit_data.line, fmt, args);
#else
		actlog_normal(log_data.bit_data.id, log_data.bit_data.level, NULL, log_data.bit_data.line, fmt, args);
#endif
		return;
    }

#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
    actlog_nano(log_data.bit_data.id, log_data.bit_data.level, func, log_data.bit_data.line, arg_num, fmt, args);
#else
    actlog_nano(log_data.bit_data.id, log_data.bit_data.level, NULL, log_data.bit_data.line, arg_num, fmt, args);
#endif
    va_end(args);
}



#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
#ifdef CONFIG_ACTLOG_LOG_FRONT_COMPACT_FILTER
void actlog_printk_compact(uint16_t pack_data, const char *func, uint32_t log_id, uint32_t compressed_fmt, ...)
#else
void actlog_printk_compact(const char *func, uint32_t log_id, uint32_t compressed_fmt, ...)
#endif
#else
#ifdef CONFIG_ACTLOG_LOG_FRONT_COMPACT_FILTER
void actlog_printk_compact(uint16_t pack_data, uint32_t log_id, uint32_t compressed_fmt, ...)
#else
void actlog_printk_compact(uint32_t log_id, uint32_t compressed_fmt, ...)
#endif
#endif
{
    actlog_pack_data log_data;
    log_data.data = 0xFFFFFFFF;
#ifdef CONFIG_ACTLOG_LOG_FRONT_COMPACT_FILTER
    log_data.bit_data.id = (pack_data >> 8) & 0xFF;
    log_data.bit_data.level = pack_data & 0x7;
#endif

    char log_buf[CONFIG_ACTLOG_FMT_DATA_SIZE + 1];
    actdbg_cborencoder_t encoder;
    size_t bytes_written;
    actdbg_cbor_encoder_init(&encoder, actdbg_cbor_encoder_memcpy_write, log_buf, sizeof(log_buf));

    va_list args;
	va_start(args, compressed_fmt);

#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
	if(!linker_is_in_rodata(func)){
		CONFIG_ACTDBG_PRINTK("func ptr %p %x\n", func, (uint32_t)__builtin_return_address(0));
		return;
	}
#endif


#ifdef CONFIG_ACTLOG_LOG_FRONT_COMPACT_FILTER
    if(actlog_check_filter(log_data.bit_data.id, log_data.bit_data.level)){
        //CONFIG_ACTDBG_PRINTK("actlog filter failed\n");
        return;
    }
#endif

    bool success = actdbg_compact_log_serialize(&encoder, log_id, compressed_fmt, args);
    bytes_written = actdbg_cbor_encoder_deinit(&encoder);
    if (!success) {
        CONFIG_ACTDBG_PRINTK("actlog compact failed\n");
        return;
    }

    if(!actlog_inst.task_ready){
#if defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT_FILTER)
        CONFIG_ACTDBG_PRINTK("[%s][%c][cpt*]:", actlog_source_name_get(log_data.bit_data.id),  act_loglevel_info[log_data.bit_data.level]);
#else
        CONFIG_ACTDBG_PRINTK("[cpt*]:");
#endif
        for (int i = 0; i < bytes_written; i++) {
            CONFIG_ACTDBG_PRINTK("%02X ", (uint8_t)log_buf[i]);  // 打印每个字符的十六进制值
        }
        CONFIG_ACTDBG_PRINTK("\n");
        va_end(args);
        return;
	}


#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
    actlog_hexdump(log_data.bit_data.id, log_data.bit_data.level, func, log_data.bit_data.line, log_buf, bytes_written);
#else
    actlog_hexdump(log_data.bit_data.id, log_data.bit_data.level, NULL, log_data.bit_data.line, log_buf, bytes_written);
#endif

    va_end(args);
}

void actlog_handler(actlog_inst_t *log_inst)
{

    int len = 0;
    uint32_t irq_flag;
	uint32_t buf_size;

    log_message_t log_msg;

#if defined(CONFIG_ACTLOG_PRINT_DROP_COUNT)
    uint32_t drop_cnt;

    irq_flag = actdbg_osal_irq_lock();
    drop_cnt = log_inst->drop_cnt;
    if (log_inst->drop_cnt) {
        log_inst->drop_cnt = 0;
    }
    actdbg_osal_irq_unlock(irq_flag);

    if (drop_cnt){
        if (log_inst->handle->rb_drop_cb) {
            log_inst->handle->rb_drop_cb(drop_cnt);
        }
        CONFIG_ACTDBG_PRINTK("\t\t>>>log drop:%u\r\n\n", drop_cnt);
    }
#endif

    while (actdbg_rb_size_get(&log_inst->handle->fr_rb) >= sizeof(log_message_head_t)) {
		buf_size = actdbg_rb_size_get(&log_inst->handle->fr_rb);

        if (actdbg_rb_get(&log_inst->handle->fr_rb, (uint8_t *)&log_msg, sizeof(log_message_head_t)) != sizeof(log_message_head_t)) {
			CONFIG_ACTDBG_PRINTK("read head data err\n");
			continue;
        }

        if (log_msg.nano.type >= ACTLOG_MAX_MSG_TYPE || log_msg.nano.level == 0) {
            CONFIG_ACTDBG_PRINTK("actlog read head err:%x %x %x %x\n", log_msg.nano.type, log_msg.nano.level, actdbg_rb_size_get(&log_inst->handle->fr_rb), buf_size);
            irq_flag = actdbg_osal_irq_lock();
            actdbg_rb_reset(&log_inst->handle->fr_rb);
            actdbg_osal_irq_unlock(irq_flag);
			log_inst->err_cnt++;
            break;
        }

        if (log_msg.nano.type == ACTLOG_MSG_NANO_LOG){
            len = (log_msg.nano.arg_num + 1) << 2;

            if (actdbg_rb_get(&log_inst->handle->fr_rb, (uint8_t *)&log_msg.nano.fmt, len) != len) {
				CONFIG_ACTDBG_PRINTK("read data err:%x %x\n", log_msg.nano.arg_num, len);
                continue;
            }
        }else if(log_msg.normal.type == ACTLOG_MSG_LOG){
            len = log_msg.normal.str_len;

            if (actdbg_rb_get(&log_inst->handle->fr_rb, (uint8_t *)&log_msg.normal.fmt_data, len) != len) {
				CONFIG_ACTDBG_PRINTK("read data err: %x\n", len);
                continue;
            }
		}else if(log_msg.hex.type == ACTLOG_MSG_HEXDUMP){
            len = log_msg.hex.data_len;

            if (actdbg_rb_get(&log_inst->handle->fr_rb, (uint8_t *)&log_msg.hex.data, len) != len) {
				CONFIG_ACTDBG_PRINTK("read data err: %x\n", len);
                continue;
            }
		}else{
			continue;
		}

        process_log_message(log_inst->handle, &log_msg);
    }
}

void actlog_put_data(void *data, uint32_t len)
{
	int irq_flag;
    actlog_inst_t *log_inst = &actlog_inst;

	irq_flag = actdbg_osal_irq_lock();

    uint32_t free_space = actdbg_rb_space_get(&log_inst->handle->fr_rb);
    if (free_space >= len) {
        actdbg_rb_put(&log_inst->handle->fr_rb, data, len);
    }else{
        log_inst->drop_cnt++;
    }

    if (actdbg_osal_is_in_isr()){
        log_inst->irq_cnt++;
    }

	actdbg_osal_irq_unlock(irq_flag);

    if(actdbg_panic){
        actlog_handler(log_inst);
    }else{
        actdbg_osal_sem_give(log_inst->log_sem);
    }

    return;
}

void actlog_put_data_no_copy(void *head_data, uint32_t header_len, void *payload, uint32_t payload_len)
{
	int irq_flag;
    actlog_inst_t *log_inst = &actlog_inst;

	irq_flag = actdbg_osal_irq_lock();

    uint32_t free_space = actdbg_rb_space_get(&log_inst->handle->fr_rb);
    if (free_space >= (header_len + payload_len)) {
        actdbg_rb_put(&log_inst->handle->fr_rb, head_data, header_len);
		actdbg_rb_put(&log_inst->handle->fr_rb, payload, payload_len);
    }else{
        log_inst->drop_cnt++;
    }

    if (actdbg_osal_is_in_isr()){
        log_inst->irq_cnt++;
    }

	actdbg_osal_irq_unlock(irq_flag);

    if(actdbg_panic){
        actlog_handler(log_inst);
    }else{
        actdbg_osal_sem_give(log_inst->log_sem);
    }

    return;
}
