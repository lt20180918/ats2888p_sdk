#ifndef __LOG_STORAGE_H__
#define __LOG_STORAGE_H__

#define LOG_NAME_MAX 40

struct log_file_config {
    char filename[LOG_NAME_MAX]; /* Filename of this type. */
    int max_size;                /* single file max size. */
    int rotate_num;              /* The number of files that support rotate. */
};
typedef struct log_file_config *log_file_cfg_t;

struct log_file_read {
    int rotate_index; /* The rotate file index. */
    int file_offset;  /* The offset of the currently read file. */
};
typedef struct log_file_read *log_file_read_t;

struct log_file {
    log_file_cfg_t cfg;
    log_file_read_t read;
    int file_index;
    void *user_data;
    void *lock;
};
typedef struct log_file *log_file_t;

log_file_t log_storage_init(log_file_cfg_t cfg);
int log_storage_write(log_file_t log, const unsigned char *buf, unsigned int len);
int log_storage_read(log_file_t log, unsigned int rotate_num, unsigned char *buf,
                     unsigned int *len);
int log_storage_deinit(log_file_t log);

#endif
