#ifndef _OSK_VIRTIO_H_
#define _OSK_VIRTIO_H_

#include "types.h"

#define VIRTIO_SECTOR_SIZE 512

/* VirtIO 块设备请求类型 */
#define VIRTIO_BLK_T_IN    0
#define VIRTIO_BLK_T_OUT   1

/* VirtIO 状态位 */
#define VIRTIO_STATUS_ACK        1
#define VIRTIO_STATUS_DRIVER     2
#define VIRTIO_STATUS_DRIVER_OK  4
#define VIRTIO_STATUS_FEATURES_OK 8

/* Virtqueue 描述符标志 */
#define VIRTQ_DESC_F_NEXT  1
#define VIRTQ_DESC_F_WRITE 2

typedef struct PACKED virtq_desc {
    uint64_t addr;
    uint32_t len;
    uint16_t flags;
    uint16_t next;
} virtq_desc_t;

typedef struct PACKED virtq_avail {
    uint16_t flags;
    uint16_t idx;
    uint16_t ring[16];
} virtq_avail_t;

typedef struct PACKED virtq_used_elem {
    uint32_t id;
    uint32_t len;
} virtq_used_elem_t;

typedef struct PACKED virtq_used {
    uint16_t flags;
    uint16_t idx;
    virtq_used_elem_t ring[16];
} virtq_used_t;

typedef struct PACKED virtio_blk_req_hdr {
    uint32_t type;
    uint32_t reserved;
    uint64_t sector;
} virtio_blk_req_hdr_t;

/* 初始化主测试块设备 (drive=x0) */
int virtio_blk_init(void);

/* 同步读取/写入单个或多个 512 字节扇区 */
int virtio_blk_read(uint64_t sector, void *buf, uint32_t count);
int virtio_blk_write(uint64_t sector, const void *buf, uint32_t count);

/* 返回磁盘总扇区数 */
uint64_t virtio_blk_capacity(void);

#endif /* _OSK_VIRTIO_H_ */
