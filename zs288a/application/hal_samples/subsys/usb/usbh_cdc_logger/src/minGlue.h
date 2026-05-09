/*  Glue functions for the minIni library, based on the C/C++ stdio library
 *
 *  Or better said: this file contains macros that maps the function interface
 *  used by minIni to the standard C/C++ file I/O functions.
 *
 *  By CompuPhase, 2008-2014
 *  This "glue file" is in the public domain. It is distributed without
 *  warranties or conditions of any kind, either express or implied.
 */
/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* map required file I/O types and functions to the standard C library */
#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <stdio.h>
#include <string.h>

#define INI_BUFFERSIZE (256)

#define INI_FILETYPE struct fs_file_t
// #define ini_openread(filename,file)     ((fs_open_init(file,(filename),  FS_O_READ)) == 0)
static inline bool ini_openread(const char *filename, INI_FILETYPE *file)
{
    fs_file_t_init(file);
    return fs_open(file, filename, FS_O_READ) == 0;
}

// #define ini_openwrite(filename,file)    ((fs_open_init(file,(filename), FS_O_CREATE |
// FS_O_WRITE)) ==0)
static inline bool ini_openwrite(const char *filename, INI_FILETYPE *file)
{
    fs_file_t_init(file);
    return fs_open(file, filename, FS_O_CREATE | FS_O_WRITE) == 0;
}

// #define ini_openrewrite(filename,file)  ((fs_open_init(file,(filename), FS_O_CREATE | FS_O_RDWR))
// ==0)
static inline bool ini_openrewrite(const char *filename, INI_FILETYPE *file)
{
    fs_file_t_init(file);
    return fs_open(file, filename, FS_O_CREATE | FS_O_RDWR) == 0;
}

// #define ini_close(file)                 (fs_close(file) == 0)
static inline bool ini_close(INI_FILETYPE *file)
{
    return fs_close(file) == 0;
}

// #define ini_read(buffer,size,file)      (fgets_impl((buffer),(size),file))
static inline char *ini_read(char *buf, int size, struct fs_file_t *file)
{
    int ret = 0;
    char c;
    int i = 0;
    while (i < (size - 1)) {
        ret = fs_read(file, &c, 1);
        if (ret <= 0) {
            // End of file or error
            break;
        }

        buf[i++] = c;
        if (c == '\n') {
            break;
        }
    }
    buf[i] = '\0'; // Null-terminate the string
    if (i == 0 && ret <= 0) {
        return NULL; // No data read or end of file
    }
    return buf;
}

// #define ini_write(buffer,file)          (fs_write(file, (buffer), strlen(buffer)) >= 0)
static inline bool ini_write(char *buf, struct fs_file_t *file)
{
    return fs_write(file, buf, strlen(buf)) >= 0;
}

// #define ini_rename(source,dest)         (fs_rename((source), (dest)) == 0)
static inline bool ini_rename(const char *source, const char *dest)
{
    return fs_rename((source), (dest)) == 0;
}

// #define ini_remove(filename)            (fs_unlink(filename) == 0)
static inline bool ini_remove(char *filename)
{
    return fs_unlink(filename) == 0;
}

#define INI_FILEPOS off_t
// #define ini_tell(file,pos)              (*(pos) = fs_tell(file))
static inline INI_FILEPOS ini_tell(INI_FILETYPE *file, INI_FILEPOS *pos)
{
    *pos = fs_tell(file);
    return *pos;
}
// #define ini_seek(file,pos)              (fs_seek(file, *(pos), FS_SEEK_SET) == 0)
static inline int ini_seek(INI_FILETYPE *file, INI_FILEPOS *pos)
{
    return fs_seek(file, *(pos), FS_SEEK_SET) == 0;
}

#define PORTABLE_STRNICMP
#define INI_OPENREWRITE

/* for floating-point support, define additional types and functions */
// #define INI_REAL                        float
// #define ini_ftoa(string,value)          sprintf((string),"%f",(value))
// #define ini_atof(string)                (INI_REAL)strtod((string),NULL)
