/*
 * kernel/arch/riscv64/virtio_mmio.c
 * RISC-V 64 QEMU virt 平台 VirtIO-MMIO 块设备驱动（兼容 v1 Legacy 与 v2 Modern）。
 * 评测命令：-device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0
 */
#include "virtio.h"
#include "hal.h"
#include "kprintf.h"

#define VIRTIO_MMIO_BASE   0x10001000UL
#define VIRTIO_MMIO_STRIDE 0x1000UL
#define VIRTIO_MMIO_SLOTS  8

#define REG_MAGIC          0x000
#define REG_VERSION        0x004
#define REG_DEVICE_ID      0x008
#define REG_DEV_FEATURES   0x010
#define REG_DRV_FEATURES   0x020
#define REG_GUEST_PAGE_SZ  0x028
#define REG_QUEUE_SEL      0x030
#define REG_QUEUE_NUM_MAX  0x034
#define REG_QUEUE_NUM      0x038
#define REG_QUEUE_ALIGN    0x03C
#define REG_QUEUE_PFN      0x040
#define REG_QUEUE_READY    0x044
#define REG_QUEUE_NOTIFY   0x050
#define REG_STATUS         0x070
#define REG_QUEUE_DESC_LO  0x080
#define REG_QUEUE_DESC_HI  0x084
#define REG_QUEUE_AVAIL_LO 0x090
#define REG_QUEUE_AVAIL_HI 0x094
#define REG_QUEUE_USED_LO  0x0A0
#define REG_QUEUE_USED_HI  0x0A4
#define REG_CONFIG         0x100

static uintptr_t g_mmio_base = 0;
static uint32_t  g_version   = 0;
static uint64_t  g_capacity  = 0;

/* 4KB 对齐的 Virtqueue 环结构 */
static struct {
    virtq_desc_t  desc[16];
    virtq_avail_t avail;
    uint8_t       pad[PAGE_SIZE - sizeof(virtq_desc_t) * 16 - sizeof(virtq_avail_t)];
    virtq_used_t  used;
} ALIGNED(PAGE_SIZE) g_vq;

static uint16_t g_last_used = 0;

static inline uint32_t mmio_r32(uint32_t off) {
    return *(volatile uint32_t *)(g_mmio_base + off);
}

static inline void mmio_w32(uint32_t off, uint32_t val) {
    *(volatile uint32_t *)(g_mmio_base + off) = val;
}

int virtio_blk_init(void) {
    /* 扫描 QEMU virt 的 8 个 VirtIO MMIO 槽位，定位首个块设备 (DeviceID == 2) */
    for (int i = 0; i < VIRTIO_MMIO_SLOTS; i++) {
        uintptr_t base = VIRTIO_MMIO_BASE + (uintptr_t)i * VIRTIO_MMIO_STRIDE;
        uint32_t magic = *(volatile uint32_t *)(base + REG_MAGIC);
        uint32_t devid = *(volatile uint32_t *)(base + REG_DEVICE_ID);
        if (magic == 0x74726976U && devid == 2U) {
            g_mmio_base = base;
            g_version   = *(volatile uint32_t *)(base + REG_VERSION);
            break;
        }
    }
    if (g_mmio_base == 0) return -1;

    /* 复位并协商特性 */
    mmio_w32(REG_STATUS, 0);
    mmio_w32(REG_STATUS, VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER);
    (void)mmio_r32(REG_DEV_FEATURES);
    mmio_w32(REG_DRV_FEATURES, 0);

    if (g_version >= 2) {
        mmio_w32(REG_STATUS, VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER | VIRTIO_STATUS_FEATURES_OK);
    } else {
        mmio_w32(REG_GUEST_PAGE_SZ, PAGE_SIZE);
    }

    kmemset(&g_vq, 0, sizeof(g_vq));
    mmio_w32(REG_QUEUE_SEL, 0);
    if (mmio_r32(REG_QUEUE_NUM_MAX) < 16) return -1;
    mmio_w32(REG_QUEUE_NUM, 16);

    if (g_version >= 2) {
        uint64_t desc_pa  = hal_va_to_pa((uintptr_t)g_vq.desc);
        uint64_t avail_pa = hal_va_to_pa((uintptr_t)&g_vq.avail);
        uint64_t used_pa  = hal_va_to_pa((uintptr_t)&g_vq.used);
        mmio_w32(REG_QUEUE_DESC_LO,  (uint32_t)desc_pa);
        mmio_w32(REG_QUEUE_DESC_HI,  (uint32_t)(desc_pa >> 32));
        mmio_w32(REG_QUEUE_AVAIL_LO, (uint32_t)avail_pa);
        mmio_w32(REG_QUEUE_AVAIL_HI, (uint32_t)(avail_pa >> 32));
        mmio_w32(REG_QUEUE_USED_LO,  (uint32_t)used_pa);
        mmio_w32(REG_QUEUE_USED_HI,  (uint32_t)(used_pa >> 32));
        mmio_w32(REG_QUEUE_READY, 1);
    } else {
        mmio_w32(REG_QUEUE_ALIGN, PAGE_SIZE);
        mmio_w32(REG_QUEUE_PFN, (uint32_t)(hal_va_to_pa((uintptr_t)&g_vq) >> PAGE_SHIFT));
    }

    mmio_w32(REG_STATUS, VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER |
                         (g_version >= 2 ? VIRTIO_STATUS_FEATURES_OK : 0) |
                         VIRTIO_STATUS_DRIVER_OK);

    uint64_t cap_lo = mmio_r32(REG_CONFIG);
    uint64_t cap_hi = mmio_r32(REG_CONFIG + 4);
    g_capacity = (cap_hi << 32) | cap_lo;
    return 0;
}

static int virtio_blk_rw(uint64_t sector, void *buf, uint32_t count, int is_write) {
    if (g_mmio_base == 0 || count == 0) return -1;

    static virtio_blk_req_hdr_t hdr;
    static volatile uint8_t status;

    hdr.type     = is_write ? VIRTIO_BLK_T_OUT : VIRTIO_BLK_T_IN;
    hdr.reserved = 0;
    hdr.sector   = sector;
    status       = 0xFF;

    g_vq.desc[0].addr  = hal_va_to_pa((uintptr_t)&hdr);
    g_vq.desc[0].len   = sizeof(hdr);
    g_vq.desc[0].flags = VIRTQ_DESC_F_NEXT;
    g_vq.desc[0].next  = 1;

    g_vq.desc[1].addr  = hal_va_to_pa((uintptr_t)buf);
    g_vq.desc[1].len   = count * VIRTIO_SECTOR_SIZE;
    g_vq.desc[1].flags = VIRTQ_DESC_F_NEXT | (is_write ? 0 : VIRTQ_DESC_F_WRITE);
    g_vq.desc[1].next  = 2;

    g_vq.desc[2].addr  = hal_va_to_pa((uintptr_t)&status);
    g_vq.desc[2].len   = 1;
    g_vq.desc[2].flags = VIRTQ_DESC_F_WRITE;
    g_vq.desc[2].next  = 0;

    g_vq.avail.ring[g_vq.avail.idx % 16] = 0;
    hal_mb();
    g_vq.avail.idx++;
    hal_mb();

    mmio_w32(REG_QUEUE_NOTIFY, 0);

    while (*(volatile uint16_t *)&g_vq.used.idx == g_last_used) {
        hal_mb();
    }
    g_last_used = g_vq.used.idx;
    return (status == 0) ? 0 : -1;
}

int virtio_blk_read(uint64_t sector, void *buf, uint32_t count) {
    return virtio_blk_rw(sector, buf, count, 0);
}

int virtio_blk_write(uint64_t sector, const void *buf, uint32_t count) {
    return virtio_blk_rw(sector, (void *)buf, count, 1);
}

uint64_t virtio_blk_capacity(void) {
    return g_capacity;
}
