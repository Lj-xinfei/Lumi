#ifndef _OSK_ELF_H_
#define _OSK_ELF_H_

#include "types.h"

#define EI_NIDENT 16
#define ELFMAG0   0x7f
#define ELFMAG1   'E'
#define ELFMAG2   'L'
#define ELFMAG3   'F'

#define ELFCLASS64 2
#define PT_LOAD    1

typedef struct PACKED elf64_ehdr {
    uint8_t  e_ident[EI_NIDENT];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} elf64_ehdr_t;

typedef struct PACKED elf64_phdr {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} elf64_phdr_t;

typedef struct elf_load_result {
    uintptr_t entry;
    uintptr_t brk_end;
    uintptr_t phdr_vaddr;
    uint16_t  phent;
    uint16_t  phnum;
} elf_load_result_t;

/* 从 EXT4 路径装载 ELF64 可执行文件 */
int elf_load_from_ext4(const char *path, elf_load_result_t *res);

#endif /* _OSK_ELF_H_ */
