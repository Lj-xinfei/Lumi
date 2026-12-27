#ifndef _OSK_EXT4_H_
#define _OSK_EXT4_H_

#include "types.h"

#define EXT4_SUPER_MAGIC 0xEF53
#define EXT4_ROOT_INO    2

#define EXT4_FT_REG_FILE 1
#define EXT4_FT_DIR      2
#define EXT4_FT_SYMLINK  7

typedef struct ext4_file_info {
    uint32_t ino;
    uint64_t size;
    uint16_t mode;
    uint8_t  file_type;
} ext4_file_info_t;

typedef void (*ext4_dir_cb_t)(const char *name, uint32_t ino, uint8_t file_type, void *ctx);

/* 挂载无分区表 EXT4 根文件系统 */
int ext4_mount(void);

/* 按绝对路径解析文件或目录 Inode */
int ext4_lookup(const char *path, ext4_file_info_t *out);

/* 遍历指定目录 */
int ext4_readdir(const char *dir_path, ext4_dir_cb_t cb, void *ctx);

/* 读取文件内容 */
ssize_t ext4_read_file(uint32_t ino, uint64_t offset, void *buf, size_t len);

#endif /* _OSK_EXT4_H_ */
