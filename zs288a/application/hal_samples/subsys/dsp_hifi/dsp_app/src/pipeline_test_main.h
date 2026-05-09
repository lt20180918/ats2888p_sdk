#ifndef __PIPELINE_TEST_MAIN_H__
#define __PIPELINE_TEST_MAIN_H__
#include <sdfs.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/fs/fs.h>
#include "acts_ringbuf.h"
#include "dsp_session_hal.h"
#include "dsp_app.h"

extern int pipeline_test_main(dsp_app_context_t *ctx);

#endif
