/*
 * kernel/fs/ext4.c
 * 无分区表 EXT4 文件系统驱动：
 * - 支持 Superblock (偏移 1024)、32B/64B Block Group Descriptor
 * - 支持 EXT4 Extent Tree (含多层索引节点) 与传统直接/间接块寻址
 * - 支持目录遍历与任意偏移文件读取
 */
#include "ext4.h"
#include "virtio.h"
#include "mm.h"
#include "kprintf.h"

#define EXT4_EXTENTS_FL    0x00080000U
#define EXT4_EXT_MAGIC     0xF30AU
#define EXT4_FEATURE_INCOMPAT_64BIT 0x0080U

typedef struct PACKED ext4_super_block {
    uint32_t s_inodes_count;
    uint32_t s_blocks_count_lo;
    uint32_t s_r_blocks_count_lo;
    uint32_t s_free_blocks_count_lo;
    uint32_t s_free_inodes_count;
    uint32_t s_first_data_block;
    uint32_t s_log_block_size;
    uint32_t s_log_cluster_size;
    uint32_t s_blocks_per_group;
    uint32_t s_clusters_per_group;
    uint32_t s_inodes_per_group;
    uint32_t s_mtime;
    uint32_t s_wtime;
    uint16_t s_mnt_count;
    uint16_t s_max_mnt_count;
    uint16_t s_magic;
    uint16_t s_state;
    uint16_t s_errors;
    uint16_t s_minor_rev_level;
    uint32_t s_lastcheck;
    uint32_t s_checkinterval;
    uint32_t s_creator_os;
    uint32_t s_rev_level;
    uint16_t s_def_resuid;
    uint16_t s_def_resgid;
    uint32_t s_first_ino;
    uint16_t s_inode_size;
    uint16_t s_block_group_nr;
    uint32_t s_feature_compat;
    uint32_t s_feature_incompat;
    uint32_t s_feature_ro_compat;
    uint8_t  s_uuid[16];
    char     s_volume_name[16];
    char     s_last_mounted[64];
    uint32_t s_algorithm_usage_bitmap;
    uint8_t  s_prealloc_blocks;
    uint8_t  s_prealloc_dir_blocks;
    uint16_t s_reserved_gdt_blocks;
    uint8_t  s_journal_uuid[16];
    uint32_t s_journal_inum;
    uint32_t s_journal_dev;
    uint32_t s_last_orphan;
    uint32_t s_hash_seed[4];
    uint8_t  s_def_hash_version;
    uint8_t  s_jnl_backup_type;
    uint16_t s_desc_size;
} ext4_super_block_t;

typedef struct PACKED ext4_group_desc {
    uint32_t bg_block_bitmap_lo;
    uint32_t bg_inode_bitmap_lo;
    uint32_t bg_inode_table_lo;
    uint16_t bg_free_blocks_count_lo;
    uint16_t bg_free_inodes_count_lo;
    uint16_t bg_used_dirs_count_lo;
    uint16_t bg_flags;
    uint32_t bg_exclude_bitmap_lo;
    uint16_t bg_block_bitmap_csum_lo;
    uint16_t bg_inode_bitmap_csum_lo;
    uint16_t bg_itable_unused_lo;
    uint16_t bg_checksum;
    uint32_t bg_block_bitmap_hi;
    uint32_t bg_inode_bitmap_hi;
    uint32_t bg_inode_table_hi;
} ext4_group_desc_t;

typedef struct PACKED ext4_inode {
    uint16_t i_mode;
    uint16_t i_uid;
    uint32_t i_size_lo;
    uint32_t i_atime;
    uint32_t i_ctime;
    uint32_t i_mtime;
    uint32_t i_dtime;
    uint16_t i_gid;
    uint16_t i_links_count;
    uint32_t i_blocks_lo;
    uint32_t i_flags;
    uint32_t i_osd1;
    uint32_t i_block[15];
    uint32_t i_generation;
    uint32_t i_file_acl_lo;
    uint32_t i_size_high;
} ext4_inode_t;

typedef struct PACKED ext4_extent_header {
    uint16_t eh_magic;
    uint16_t eh_entries;
    uint16_t eh_max;
    uint16_t eh_depth;
    uint32_t eh_generation;
} ext4_extent_header_t;

typedef struct PACKED ext4_extent_idx {
    uint32_t ei_block;
    uint32_t ei_leaf_lo;
    uint16_t ei_leaf_hi;
    uint16_t ei_unused;
} ext4_extent_idx_t;

typedef struct PACKED ext4_extent {
    uint32_t ee_block;
    uint16_t ee_len;
    uint16_t ee_start_hi;
    uint32_t ee_start_lo;
} ext4_extent_t;

typedef struct PACKED ext4_dir_entry_2 {
    uint32_t inode;
    uint16_t rec_len;
    uint8_t  name_len;
    uint8_t  file_type;
    char     name[];
} ext4_dir_entry_2_t;

static struct {
    bool     mounted;
    uint32_t block_size;
    uint32_t inodes_per_group;
    uint32_t inode_size;
    uint32_t desc_size;
    uint32_t first_data_block;
} g_fs;

static int read_disk_bytes(uint64_t byte_off, void *dst, size_t len) {
    uint8_t sec_buf[VIRTIO_SECTOR_SIZE];
    uint8_t *out = (uint8_t *)dst;

    while (len > 0) {
        uint64_t sec = byte_off / VIRTIO_SECTOR_SIZE;
        size_t off   = (size_t)(byte_off % VIRTIO_SECTOR_SIZE);
        size_t chunk = MIN(len, VIRTIO_SECTOR_SIZE - off);

        if (virtio_blk_read(sec, sec_buf, 1) != 0) return -1;
        kmemcpy(out, sec_buf + off, chunk);

        byte_off += chunk;
        out      += chunk;
        len      -= chunk;
    }
    return 0;
}

static int read_fs_block(uint64_t blk_no, void *dst) {
    return read_disk_bytes(blk_no * g_fs.block_size, dst, g_fs.block_size);
}

int ext4_mount(void) {
    uint8_t sb_raw[1024];
    if (read_disk_bytes(1024, sb_raw, sizeof(sb_raw)) != 0) {
        return -1;
    }
    const ext4_super_block_t *sb = (const ext4_super_block_t *)sb_raw;
    if (sb->s_magic != EXT4_SUPER_MAGIC) {
        kprintf("[EXT4] Invalid superblock magic: 0x%x\n", sb->s_magic);
        return -1;
    }

    g_fs.block_size       = 1024U << sb->s_log_block_size;
    g_fs.inodes_per_group = sb->s_inodes_per_group;
    g_fs.inode_size       = (sb->s_rev_level >= 1 && sb->s_inode_size >= 128) ? sb->s_inode_size : 128;
    g_fs.desc_size        = ((sb->s_feature_incompat & EXT4_FEATURE_INCOMPAT_64BIT) && sb->s_desc_size >= 64)
                            ? sb->s_desc_size : 32;
    g_fs.first_data_block = sb->s_first_data_block;
    g_fs.mounted          = true;

    kprintf("[EXT4] Mounted raw EXT4: block_size=%u inode_size=%u desc_size=%u\n",
            g_fs.block_size, g_fs.inode_size, g_fs.desc_size);
    return 0;
}

static int read_inode(uint32_t ino, ext4_inode_t *out) {
    if (!g_fs.mounted || ino == 0) return -1;

    uint32_t group = (ino - 1) / g_fs.inodes_per_group;
    uint32_t index = (ino - 1) % g_fs.inodes_per_group;

    uint64_t gdt_block = (g_fs.block_size == 1024) ? 2 : 1;
    uint64_t gd_offset = gdt_block * g_fs.block_size + (uint64_t)group * g_fs.desc_size;

    ext4_group_desc_t gd;
    kmemset(&gd, 0, sizeof(gd));
    if (read_disk_bytes(gd_offset, &gd, MIN(sizeof(gd), (size_t)g_fs.desc_size)) != 0) {
        return -1;
    }

    uint64_t itable_blk = (uint64_t)gd.bg_inode_table_lo;
    if (g_fs.desc_size >= 64) {
        itable_blk |= ((uint64_t)gd.bg_inode_table_hi << 32);
    }

    uint64_t ino_offset = itable_blk * g_fs.block_size + (uint64_t)index * g_fs.inode_size;
    return read_disk_bytes(ino_offset, out, sizeof(ext4_inode_t));
}

static uint64_t extent_lookup_block(const uint8_t *node_buf, uint32_t lblock) {
    const ext4_extent_header_t *hdr = (const ext4_extent_header_t *)node_buf;
    if (hdr->eh_magic != EXT4_EXT_MAGIC) return 0;

    if (hdr->eh_depth == 0) {
        const ext4_extent_t *ext = (const ext4_extent_t *)(hdr + 1);
        for (uint16_t i = 0; i < hdr->eh_entries; i++) {
            uint32_t len = ext[i].ee_len & 0x7FFFU;
            if (lblock >= ext[i].ee_block && lblock < ext[i].ee_block + len) {
                uint64_t start = ((uint64_t)ext[i].ee_start_hi << 32) | ext[i].ee_start_lo;
                return start + (lblock - ext[i].ee_block);
            }
        }
        return 0;
    }

    const ext4_extent_idx_t *idx = (const ext4_extent_idx_t *)(hdr + 1);
    int chosen = -1;
    for (uint16_t i = 0; i < hdr->eh_entries; i++) {
        if (lblock >= idx[i].ei_block) chosen = (int)i;
        else break;
    }
    if (chosen < 0) return 0;

    uint64_t child_blk = ((uint64_t)idx[chosen].ei_leaf_hi << 32) | idx[chosen].ei_leaf_lo;
    uint8_t *child_buf = (uint8_t *)kmalloc(g_fs.block_size);
    if (!child_buf) return 0;

    uint64_t res = 0;
    if (read_fs_block(child_blk, child_buf) == 0) {
        res = extent_lookup_block(child_buf, lblock);
    }
    kfree(child_buf);
    return res;
}

static uint64_t inode_get_pblock(const ext4_inode_t *inode, uint32_t lblock) {
    if (inode->i_flags & EXT4_EXTENTS_FL) {
        return extent_lookup_block((const uint8_t *)inode->i_block, lblock);
    }
    if (lblock < 12) {
        return inode->i_block[lblock];
    }
    uint32_t ptrs = g_fs.block_size / sizeof(uint32_t);
    if (lblock < 12 + ptrs && inode->i_block[12] != 0) {
        uint32_t *ind = (uint32_t *)kmalloc(g_fs.block_size);
        if (!ind) return 0;
        uint64_t res = 0;
        if (read_fs_block(inode->i_block[12], ind) == 0) {
            res = ind[lblock - 12];
        }
        kfree(ind);
        return res;
    }
    return 0;
}

ssize_t ext4_read_file(uint32_t ino, uint64_t offset, void *buf, size_t len) {
    ext4_inode_t inode;
    if (read_inode(ino, &inode) != 0) return -1;

    uint64_t fsize = ((uint64_t)inode.i_size_high << 32) | inode.i_size_lo;
    if (offset >= fsize) return 0;
    if (offset + len > fsize) len = (size_t)(fsize - offset);

    uint8_t *blk_buf = (uint8_t *)kmalloc(g_fs.block_size);
    if (!blk_buf) return -1;

    uint8_t *out = (uint8_t *)buf;
    size_t done = 0;
    while (done < len) {
        uint32_t lblk  = (uint32_t)((offset + done) / g_fs.block_size);
        size_t   boff  = (size_t)((offset + done) % g_fs.block_size);
        size_t   chunk = MIN(len - done, g_fs.block_size - boff);

        uint64_t pblk = inode_get_pblock(&inode, lblk);
        if (pblk == 0) {
            kmemset(out + done, 0, chunk);
        } else {
            if (read_fs_block(pblk, blk_buf) != 0) {
                kfree(blk_buf);
                return -1;
            }
            kmemcpy(out + done, blk_buf + boff, chunk);
        }
        done += chunk;
    }

    kfree(blk_buf);
    return (ssize_t)done;
}

static int scan_dir_ino(uint32_t dir_ino, ext4_dir_cb_t cb, void *ctx) {
    ext4_inode_t inode;
    if (read_inode(dir_ino, &inode) != 0) return -1;

    uint64_t dir_size = inode.i_size_lo;
    uint8_t *dir_buf = (uint8_t *)kmalloc((size_t)dir_size);
    if (!dir_buf) return -1;

    if (ext4_read_file(dir_ino, 0, dir_buf, (size_t)dir_size) < 0) {
        kfree(dir_buf);
        return -1;
    }

    uint64_t pos = 0;
    while (pos + sizeof(ext4_dir_entry_2_t) <= dir_size) {
        const ext4_dir_entry_2_t *de = (const ext4_dir_entry_2_t *)(dir_buf + pos);
        if (de->rec_len == 0) break;
        if (de->inode != 0 && de->name_len > 0) {
            char name[256];
            size_t nlen = MIN((size_t)de->name_len, sizeof(name) - 1);
            kmemcpy(name, de->name, nlen);
            name[nlen] = '\0';
            cb(name, de->inode, de->file_type, ctx);
        }
        pos += de->rec_len;
    }

    kfree(dir_buf);
    return 0;
}

typedef struct lookup_ctx {
    const char *target;
    bool        found;
    uint32_t    ino;
    uint8_t     ftype;
} lookup_ctx_t;

static void lookup_cb(const char *name, uint32_t ino, uint8_t ftype, void *arg) {
    lookup_ctx_t *ctx = (lookup_ctx_t *)arg;
    if (!ctx->found && kstrcmp(name, ctx->target) == 0) {
        ctx->found = true;
        ctx->ino   = ino;
        ctx->ftype = ftype;
    }
}

int ext4_lookup(const char *path, ext4_file_info_t *out) {
    if (!g_fs.mounted || !path || !out) return -1;

    uint32_t cur_ino = EXT4_ROOT_INO;
    uint8_t  cur_ft  = EXT4_FT_DIR;

    const char *p = path;
    while (*p == '/') p++;

    while (*p) {
        char comp[256];
        size_t i = 0;
        while (*p && *p != '/' && i < sizeof(comp) - 1) {
            comp[i++] = *p++;
        }
        comp[i] = '\0';
        while (*p == '/') p++;

        if (i == 0 || kstrcmp(comp, ".") == 0) continue;

        lookup_ctx_t ctx = { comp, false, 0, 0 };
        if (scan_dir_ino(cur_ino, lookup_cb, &ctx) != 0 || !ctx.found) {
            return -1;
        }
        cur_ino = ctx.ino;
        cur_ft  = ctx.ftype;
    }

    ext4_inode_t inode;
    if (read_inode(cur_ino, &inode) != 0) return -1;

    out->ino       = cur_ino;
    out->size      = ((uint64_t)inode.i_size_high << 32) | inode.i_size_lo;
    out->mode      = inode.i_mode;
    out->file_type = cur_ft;
    return 0;
}

int ext4_readdir(const char *dir_path, ext4_dir_cb_t cb, void *ctx) {
    ext4_file_info_t info;
    if (ext4_lookup(dir_path, &info) != 0) return -1;
    return scan_dir_ino(info.ino, cb, ctx);
}
