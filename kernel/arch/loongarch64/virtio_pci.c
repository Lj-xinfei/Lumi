/*
 * kernel/arch/loongarch64/virtio_pci.c
 * LoongArch 64 QEMU virt 平台 Modern VirtIO 1.0 PCI 块设备驱动：
 * - 通过 PCI ECAM (0x20000000) 枚举 VirtIO 块设备 (Vendor 0x1AF4, Device 0x1001/0x1042)
 * - 自动分配 64-bit MMIO BAR (PCI MMIO 窗口 0x40000000) 并解析 VirtIO PCI Capability 链
 */
#include "virtio.h"
#include "hal.h"
#include "kprintf.h"

#define DMW0_BASE        0x8000000000000000UL
#define PCI_ECAM_BASE    (DMW0_BASE | 0x20000000UL)
#define PCI_MMIO_ALLOC   0x40000000UL

#define VIRTIO_PCI_CAP_COMMON_CFG 1
#define VIRTIO_PCI_CAP_NOTIFY_CFG 2
#define VIRTIO_PCI_CAP_DEVICE_CFG 4

typedef struct PACKED virtio_pci_common_cfg {
    uint32_t device_feature_select;
    uint32_t device_feature;
    uint32_t driver_feature_select;
    uint32_t driver_feature;
    uint16_t msix_config;
    uint16_t num_queues;
    uint8_t  device_status;
    uint8_t  config_generation;
    uint16_t queue_select;
    uint16_t queue_size;
    uint16_t queue_msix_vector;
    uint16_t queue_enable;
    uint16_t queue_notify_off;
    uint64_t queue_desc;
    uint64_t queue_driver;
    uint64_t queue_device;
} virtio_pci_common_cfg_t;

static volatile virtio_pci_common_cfg_t *g_common = NULL;
static volatile uint16_t *g_notify_base = NULL;
static uint32_t g_notify_mult = 0;
static uint64_t g_capacity = 0;

static struct {
    virtq_desc_t  desc[16];
    virtq_avail_t avail;
    uint8_t       pad[PAGE_SIZE - sizeof(virtq_desc_t) * 16 - sizeof(virtq_avail_t)];
    virtq_used_t  used;
} ALIGNED(PAGE_SIZE) g_vq;

static uint16_t g_last_used = 0;

static inline uintptr_t pci_cfg_addr(uint8_t bus, uint8_t dev, uint8_t fn, uint16_t off) {
    return PCI_ECAM_BASE | ((uintptr_t)bus << 20) | ((uintptr_t)dev << 15) |
           ((uintptr_t)fn << 12) | (off & 0xFFFU);
}

static inline uint32_t pci_r32(uint8_t bus, uint8_t dev, uint8_t fn, uint16_t off) {
    return *(volatile uint32_t *)pci_cfg_addr(bus, dev, fn, off);
}

static inline void pci_w32(uint8_t bus, uint8_t dev, uint8_t fn, uint16_t off, uint32_t v) {
    *(volatile uint32_t *)pci_cfg_addr(bus, dev, fn, off) = v;
}

static inline uint8_t pci_r8(uint8_t bus, uint8_t dev, uint8_t fn, uint16_t off) {
    return *(volatile uint8_t *)pci_cfg_addr(bus, dev, fn, off);
}

int virtio_blk_init(void) {
    int found_dev = -1;
    for (uint8_t dev = 0; dev < 32; dev++) {
        uint32_t id = pci_r32(0, dev, 0, 0x00);
        uint16_t vendor = (uint16_t)(id & 0xFFFF);
        uint16_t device = (uint16_t)(id >> 16);
        if (vendor == 0x1AF4 && (device == 0x1001 || device == 0x1042)) {
            found_dev = dev;
            break;
        }
    }
    if (found_dev < 0) return -1;

    uint8_t dev = (uint8_t)found_dev;
    /* 为 BAR4 分配 PCI MMIO 地址并启用 Memory Space + Bus Master */
    uint64_t bar4_pa = PCI_MMIO_ALLOC + ((uint64_t)dev << 20);
    pci_w32(0, dev, 0, 0x20, (uint32_t)(bar4_pa & 0xFFFFFFFFUL));
    pci_w32(0, dev, 0, 0x24, (uint32_t)(bar4_pa >> 32));
    uint32_t cmd = pci_r32(0, dev, 0, 0x04);
    pci_w32(0, dev, 0, 0x04, cmd | 0x06U);

    uintptr_t bar4_va = DMW0_BASE | bar4_pa;
    volatile uint32_t *dev_cfg = NULL;

    /* 遍历 PCI Capabilities 链表寻找 VirtIO Vendor-Specific Capabilities (ID=0x09) */
    uint8_t cap_ptr = pci_r8(0, dev, 0, 0x34);
    while (cap_ptr != 0) {
        uint8_t cap_id   = pci_r8(0, dev, 0, cap_ptr);
        uint8_t cap_next = pci_r8(0, dev, 0, cap_ptr + 1);
        if (cap_id == 0x09) {
            uint8_t  cfg_type = pci_r8(0, dev, 0, cap_ptr + 3);
            uint32_t offset   = pci_r32(0, dev, 0, cap_ptr + 8);
            if (cfg_type == VIRTIO_PCI_CAP_COMMON_CFG) {
                g_common = (volatile virtio_pci_common_cfg_t *)(bar4_va + offset);
            } else if (cfg_type == VIRTIO_PCI_CAP_NOTIFY_CFG) {
                g_notify_base = (volatile uint16_t *)(bar4_va + offset);
                g_notify_mult = pci_r32(0, dev, 0, cap_ptr + 16);
            } else if (cfg_type == VIRTIO_PCI_CAP_DEVICE_CFG) {
                dev_cfg = (volatile uint32_t *)(bar4_va + offset);
            }
        }
        cap_ptr = cap_next;
    }

    if (!g_common || !g_notify_base) return -1;

    g_common->device_status = 0;
    g_common->device_status = VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER;
    g_common->driver_feature_select = 0;
    g_common->driver_feature = 0;
    g_common->device_status = VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER | VIRTIO_STATUS_FEATURES_OK;

    kmemset(&g_vq, 0, sizeof(g_vq));
    g_common->queue_select = 0;
    g_common->queue_size   = 16;
    g_common->queue_desc   = hal_va_to_pa((uintptr_t)g_vq.desc);
    g_common->queue_driver = hal_va_to_pa((uintptr_t)&g_vq.avail);
    g_common->queue_device = hal_va_to_pa((uintptr_t)&g_vq.used);
    g_common->queue_enable = 1;

    g_common->device_status = VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER |
                              VIRTIO_STATUS_FEATURES_OK | VIRTIO_STATUS_DRIVER_OK;

    if (dev_cfg) {
        g_capacity = ((uint64_t)dev_cfg[1] << 32) | dev_cfg[0];
    }
    return 0;
}

static int virtio_pci_rw(uint64_t sector, void *buf, uint32_t count, int is_write) {
    if (!g_common || count == 0) return -1;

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

    uint16_t notify_off = g_common->queue_notify_off;
    volatile uint16_t *doorbell = (volatile uint16_t *)((uintptr_t)g_notify_base +
                                  (uintptr_t)notify_off * g_notify_mult);
    *doorbell = 0;

    while (*(volatile uint16_t *)&g_vq.used.idx == g_last_used) {
        hal_mb();
    }
    g_last_used = g_vq.used.idx;
    return (status == 0) ? 0 : -1;
}

int virtio_blk_read(uint64_t sector, void *buf, uint32_t count) {
    return virtio_pci_rw(sector, buf, count, 0);
}

int virtio_blk_write(uint64_t sector, const void *buf, uint32_t count) {
    return virtio_pci_rw(sector, (void *)buf, count, 1);
}

uint64_t virtio_blk_capacity(void) {
    return g_capacity;
}
