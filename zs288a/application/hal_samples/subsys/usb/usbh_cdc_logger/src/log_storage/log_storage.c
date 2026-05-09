#include "log_storage.h"
#include "log_storage_port.h"
#include <stdio.h>
#include <string.h>

static int log_storage_init_file_index(log_file_t log)
{
    LOGF_FILETYPE f;
    char index_filename[LOG_NAME_MAX + 10] = {0};
    snprintf(index_filename, sizeof(index_filename), "%s.idx", log->cfg->filename);

    if (logf_file_exists(index_filename)) {
        (void)logf_openro(index_filename, &f);
        (void)logf_seek(&f, 0, SEEK_SET);
        (void)logf_read(&(log->file_index), sizeof(int), &f);
        (void)logf_close(&f);
    } else {
        LOGF_DEBUG("%s is not exists.\r\n", index_filename);
        log->file_index = 0;
        (void)logf_openrw(index_filename, &f);
        (void)logf_seek(&f, 0, SEEK_SET);
        (void)logf_write(&(log->file_index), sizeof(int), &f);
        (void)logf_close(&f);
    }
    return 0;
}

static int log_storage_update_file_index(log_file_t log)
{
    LOGF_FILETYPE f;
    char index_filename[LOG_NAME_MAX + 10] = {0};
    snprintf(index_filename, sizeof(index_filename), "%s.idx", log->cfg->filename);
    log->file_index = (log->file_index + 1) % log->cfg->rotate_num;
    if (logf_file_exists(index_filename)) {
        (void)logf_openrw(index_filename, &f);
        (void)logf_seek(&f, 0, SEEK_SET);
        (void)logf_write(&(log->file_index), sizeof(int), &f);
        (void)logf_close(&f);
    } else {
        log->file_index = 0;
        (void)logf_openrw(index_filename, &f);
        (void)logf_seek(&f, 0, SEEK_SET);
        (void)logf_write(&(log->file_index), sizeof(int), &f);
        (void)logf_close(&f);
    }
    return 0;
}

log_file_t log_storage_init(log_file_cfg_t cfg)
{
    log_file_t log = NULL;
    log_file_cfg_t log_cfg = NULL;
    log_file_read_t log_read = NULL;
    //    LOGF_FILETYPE f;

    log = (log_file_t)LOG_MALLOC(sizeof(struct log_file_config));
    if (log == NULL) {
        goto error;
    }

    log_cfg = (log_file_cfg_t)LOG_MALLOC(sizeof(struct log_file_config));
    if (log_cfg == NULL) {
        LOG_FREE(log);
        log = NULL;
        goto error;
    }

    log_read = (log_file_read_t)LOG_MALLOC(sizeof(struct log_file_read));
    if (log_read == NULL) {
        LOG_FREE(log);
        log = NULL;
        LOG_FREE(log_cfg);
        log_cfg = NULL;
        goto error;
    }

    memcpy(log_cfg, cfg, sizeof(struct log_file_config));
    log_read->rotate_index = 0;
    log_read->file_offset = 0;

    log->cfg = log_cfg;
    log->read = log_read;
    log->user_data = NULL;

    log_storage_init_file_index(log);

    LOGF_DEBUG("file_index:%d\r\n", log->file_index);

error:
    return log;
}

static int log_rotate(log_file_t log)
{
    int ret = 0;
    //    LOGF_FILETYPE f;
    char new_filename[LOG_NAME_MAX + 10] = {0};
    char full_filename[LOG_NAME_MAX + 5] = {0};

    memset(new_filename, 0, sizeof(new_filename));

    snprintf(new_filename, sizeof(new_filename), "%s_%d.log", log->cfg->filename, log->file_index);
    snprintf(full_filename, sizeof(full_filename), "%s.log", log->cfg->filename);

    log_storage_update_file_index(log);

    LOGF_DEBUG("move %s to new:%s\n", full_filename, new_filename);

    if (logf_file_exists(new_filename)) {
        if (!logf_remove(new_filename)) {
            ret = -2;
            goto error;
        }
    }

    if (logf_file_exists(full_filename)) {
        if (!logf_rename(full_filename, new_filename)) {
            ret = -3;
            goto error;
        }
    }

error:
    return ret;
}

int log_storage_write(log_file_t log, const unsigned char *buf, unsigned int len)
{
    int ret = 0;
    LOGF_FILEPOS file_size = 0;
    char full_filename[LOG_NAME_MAX + 5] = {0};
    LOGF_FILETYPE f;

    if (log == NULL || log->cfg == NULL || log->read == NULL || buf == NULL || len == 0) {
        ret = -1;
        goto param_error;
    }

    snprintf(full_filename, sizeof(full_filename), "%s.log", log->cfg->filename);

    LOGF_DEBUG("fullfilename:%s\n", full_filename);
    log_file_lock();

    if (!logf_openrw(full_filename, &f)) {
        ret = -2;
        goto error;
    }

    (void)logf_seek(&f, 0L, SEEK_END);
    (void)logf_tell(&f, &file_size);
    LOGF_DEBUG("file_size:%ld\n", file_size);
    if ((file_size + len) > log->cfg->max_size) {
        if (!logf_close(&f)) {
            ret = -3;
            goto error;
        }

        int j = 0;
        j = log_rotate(log);
        LOGF_DEBUG("log rotate:%d\n", j);
        if (!logf_openrw(full_filename, &f)) {
            ret = -2;
            goto error;
        }
    }

    if (!logf_write(buf, len, &f)) {
        (void)logf_close(&f);
        ret = -4;
        goto error;
    }

error:
    if (!logf_close(&f)) {
        // TODO: check the amount of disk space, delete if there is not enough space.
        ret = -3;
        goto error;
    }
    log_file_unlock();
param_error:
    return ret;
}

int log_storage_read(log_file_t log, unsigned int rotate_num, unsigned char *buf, unsigned int *len)
{
    int ret = 0;
    LOGF_FILEPOS file_size = 0;
    char full_filename[LOG_NAME_MAX + 15] = {0};
    LOGF_FILETYPE f;

    if (log == NULL || log->cfg == NULL || log->read == NULL || buf == NULL || len == 0) {
        ret = -1;
        goto param_error;
    }

    if (rotate_num == 0) {
        snprintf(full_filename, sizeof(full_filename), "%s.log", log->cfg->filename);
    } else {
        snprintf(full_filename, sizeof(full_filename), "%s.log.%d", log->cfg->filename, rotate_num);
    }

    log_file_lock();

    if (!logf_openrw(full_filename, &f)) {
        ret = -2;
        goto error;
    }
    /* check file length. */
    (void)logf_seek(&f, 0L, SEEK_END);
    (void)logf_tell(&f, &file_size);
    LOGF_DEBUG("file_size:%ld\n", file_size);
    if (file_size < *len) {
        *len = file_size;
    }

    (void)logf_seek(&f, 0L, SEEK_SET);
    if (!logf_read(buf, *len, &f)) {
        ret = -3;
        (void)logf_close(&f);
        goto error;
    }

error:
    if (!logf_close(&f)) {
        ret = -4;
        goto error;
    }
    log_file_unlock();
param_error:
    return ret;
}

int log_storage_deinit(log_file_t log)
{
    if (log == NULL) {
        return -1;
    }

    if (log->cfg != NULL) {
        LOG_FREE(log->cfg);
    }
    if (log->read != NULL) {
        LOG_FREE(log->read);
    }
    if (log->user_data != NULL) {
        LOG_FREE(log->user_data);
    }
    LOG_FREE(log);
    return 0;
}