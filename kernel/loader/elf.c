/*
 * kernel/loader/elf.c
 * 静态 ELF64 可执行文件解析与段装载器（兼容 RISC-V 64 与 LoongArch 64）。
 */
#include "elf.h"
#include "ext4.h"
#include "mm.h"
#include "kprintf.h"

int elf_load_from_ext4(const char *path, elf_load_result_t *res) {
    if (!path || !res) return -1;

    ext4_file_info_t info;
    if (ext4_lookup(path, &info) != 0 || info.size < sizeof(elf64_ehdr_t)) {
        return -1;
    }

    elf64_ehdr_t ehdr;
    if (ext4_read_file(info.ino, 0, &ehdr, sizeof(ehdr)) != (ssize_t)sizeof(ehdr)) {
        return -1;
    }

    if (ehdr.e_ident[0] != ELFMAG0 || ehdr.e_ident[1] != ELFMAG1 ||
        ehdr.e_ident[2] != ELFMAG2 || ehdr.e_ident[3] != ELFMAG3 ||
        ehdr.e_ident[4] != ELFCLASS64) {
        return -1;
    }

    uintptr_t max_end = 0;
    uintptr_t phdr_va = 0;

    for (uint16_t i = 0; i < ehdr.e_phnum; i++) {
        elf64_phdr_t ph;
        uint64_t ph_off = ehdr.e_phoff + (uint64_t)i * ehdr.e_phentsize;
        if (ext4_read_file(info.ino, ph_off, &ph, sizeof(ph)) != (ssize_t)sizeof(ph)) {
            return -1;
        }
        if (ph.p_type != PT_LOAD || ph.p_memsz == 0) continue;

        if (ph.p_offset == 0) {
            phdr_va = (uintptr_t)(ph.p_vaddr + ehdr.e_phoff);
        }

        uint8_t *seg_dst = (uint8_t *)(uintptr_t)ph.p_vaddr;
        if (ph.p_filesz > 0) {
            if (ext4_read_file(info.ino, ph.p_offset, seg_dst, (size_t)ph.p_filesz) != (ssize_t)ph.p_filesz) {
                return -1;
            }
        }
        if (ph.p_memsz > ph.p_filesz) {
            kmemset(seg_dst + ph.p_filesz, 0, (size_t)(ph.p_memsz - ph.p_filesz));
        }

        uintptr_t seg_end = (uintptr_t)(ph.p_vaddr + ph.p_memsz);
        if (seg_end > max_end) max_end = seg_end;
    }

    res->entry      = (uintptr_t)ehdr.e_entry;
    res->brk_end    = max_end;
    res->phdr_vaddr = phdr_va;
    res->phent      = ehdr.e_phentsize;
    res->phnum      = ehdr.e_phnum;
    return 0;
}
