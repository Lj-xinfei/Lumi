/*
 * kernel/arch/loongarch64/trap.S
 * LoongArch64 例外与系统调用统一入口 (CSR EENTRY 0xC)。
 */
    .section .text
    .align 12
    .globl la64_trap_entry
la64_trap_entry:
    addi.d  $sp, $sp, -288

    st.d    $r1,  $sp,   8
    st.d    $r4,  $sp,  32
    st.d    $r5,  $sp,  40
    st.d    $r6,  $sp,  48
    st.d    $r7,  $sp,  56
    st.d    $r8,  $sp,  64
    st.d    $r9,  $sp,  72
    st.d    $r10, $sp,  80
    st.d    $r11, $sp,  88
    st.d    $r12, $sp,  96
    st.d    $r13, $sp, 104
    st.d    $r14, $sp, 112
    st.d    $r15, $sp, 120

    csrrd   $t0, 0x6          /* ERA */
    st.d    $t0, $sp, 256
    csrrd   $t0, 0x1          /* PRMD */
    st.d    $t0, $sp, 264
    csrrd   $t0, 0x5          /* ESTAT */
    st.d    $t0, $sp, 272
    csrrd   $t0, 0x7          /* BADV */
    st.d    $t0, $sp, 280

    move    $a0, $sp
    bl      kernel_trap_dispatch

    ld.d    $t0, $sp, 256
    csrwr   $t0, 0x6
    ld.d    $t0, $sp, 264
    csrwr   $t0, 0x1

    ld.d    $r1,  $sp,   8
    ld.d    $r4,  $sp,  32
    ld.d    $r5,  $sp,  40
    ld.d    $r6,  $sp,  48
    ld.d    $r7,  $sp,  56
    ld.d    $r8,  $sp,  64
    ld.d    $r9,  $sp,  72
    ld.d    $r10, $sp,  80
    ld.d    $r11, $sp,  88
    ld.d    $r12, $sp,  96
    ld.d    $r13, $sp, 104
    ld.d    $r14, $sp, 112
    ld.d    $r15, $sp, 120

    addi.d  $sp, $sp, 288
    ertn
