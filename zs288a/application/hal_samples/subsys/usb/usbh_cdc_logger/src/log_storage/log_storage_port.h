#ifndef __LOG_STORAGE_PORT_H__
#define __LOG_STORAGE_PORT_H__

#include <zephyr/kernel.h>
#include <zephyr/fs/fs.h>

#define LOG_MALLOC k_malloc
#define LOG_FREE   k_free

#define LOGF_DEBUG printk
// #define LOGF_DEBUG

static inline int fs_open_init(struct fs_file_t *zfp, const char *file_name, fs_mode_t flags)
{
    fs_file_t_init(zfp);
    return fs_open(zfp, file_name, flags);
}

static inline bool logf_file_exists(const char *file_name)
{
    struct fs_dirent entry;
    int ret = fs_stat(file_name, &entry);
    return (ret == 0);
}

#define LOGF_FILETYPE                  struct fs_file_t
#define logf_openro(filename, file)    ((fs_open_init(file, (filename), FS_O_READ)) == 0)
#define logf_openrw(filename, file)    ((fs_open_init(file, (filename), FS_O_CREATE | FS_O_RDWR)) == 0)
#define logf_close(file)               (fs_close(file) >= 0)
#define logf_read(buffer, size, file)  (fs_read(file, (buffer), (size)))
#define logf_write(buffer, size, file) (fs_write(file, (buffer), size) >= 0)
#define logf_rename(source, dest)      (fs_rename((source), (dest)) == 0)
#define logf_remove(filename)          (fs_unlink(filename) == 0)

#define LOGF_FILEPOS                 off_t
#define logf_tell(file, ppos)        (*(ppos) = fs_tell(file))
#define logf_seek(file, pos, whence) (fs_seek(file, pos, whence) == 0)

// static inline log_file_init(log_file_t log_file)
// {

// }

static inline int log_file_lock()
{
    // return k_mutex_lock(log_file->user_data);
    return 0;
}
int log_file_unlock()
{
    // return k_mutex_unlock(log_file->user_data);
    return 0;
}

#endif /* __LOG_STORAGE_PORT_H__ */