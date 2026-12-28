/* Force Unlock V3 -- Clean PS2LOGO (Exp) IOP MIPS payload (96 B total: L0..L1 + B10..B13)
 *
 * Targets: MechaCon 6.06 / 6.10 / 6.12 (BIOS 2.20 / 2.30)
 * Embedded as:
 *   - install_l0l1_cleanlogo[32]   (NVM words 328..343, 8 MIPS insns)
 *   - install_b10b13_cleanlogo[64] (NVM words 280..311, 16 MIPS insns)
 *
 * How it works:
 *   1. On EELOADCNF (r4 == 3 -> 4, PS2 CD/DVD), L0 patches CDVDMAN's sceCdRead
 *      completion hook at 0x8001E43C and flushes the IOP I-cache (0x00002F40).
 *   2. On every sceCdRead, L1 checks CDVDMAN's sceCdDecSet decrypt-active flag
 *      at 0x00026E30 and jumps to B10..B13 at 0x000006C0.
 *   3. B10..B13 reads CDVDMAN's current transfer struct (0x0003D414: LBA,
 *      0x0003D418: buffer, 0x0003D41C: sector count). When LBA == 0 it captures
 *      key = buf[0] and persists it at 0x000007CA; then XORs every logo byte
 *      with key in-place so PS2LOGO renders a clean logo with Retail-DEX.
 */
.set noreorder
.set noat

/* =========================================================================
 * L0..L1 (32 B): install_l0l1_cleanlogo (NVM words 328..343)
 * ========================================================================= */
.section .l0l1, "ax"
.global cleanlogo_l0l1
cleanlogo_l0l1:
    /* L0 (16 B): EELOADCNF hook installer */
    lui     $a3, 0x8002              /* $a3 = 0x80020000 */
    lw      $at, 0x0670($zero)       /* Load hook jump word from IOP 0x0670 */
    j       0x00002F40               /* FlushIcache() */
    sw      $at, -0x1BC4($a3)        /* Delay slot: patch CDVDMAN @ 0x8001E43C */

    /* L1 (16 B): CDVDMAN sceCdRead hook trampoline */
    lui     $t0, 0x0002              /* $t0 = 0x00020000 */
    lb      $at, 0x6E30($t0)         /* $at = CDVDMAN sceCdDecSet active flag [0x00026E30] */
    j       0x000006C0               /* Jump to B10..B13 unscrambler @ 0x000006C0 */
    lui     $t9, 0x0004              /* Delay slot: $t9 = 0x00040000 (base for 0x0003D41x) */

/* =========================================================================
 * B10..B13 (64 B): install_b10b13_cleanlogo (NVM words 280..311)
 * Loaded at IOP 0x000006C0..0x000006FF
 * ========================================================================= */
.section .b10b13, "ax"
.global cleanlogo_b10b13
cleanlogo_b10b13:
    beqz    $at, .Ldone              /* Skip if sceCdDecSet decrypt flag == 0 */
    lw      $a2, -0x2BE4($t9)        /* $a2 = [0x0003D41C] sector count */
    lw      $v1, -0x2BE8($t9)        /* $v1 = [0x0003D418] output buffer ptr */
    lw      $a3, -0x2BEC($t9)        /* $a3 = [0x0003D414] starting LBA */
    lb      $t3, 0x07CA($zero)       /* $t3 = persisted logo XOR key */
    sll     $a2, $a2, 11             /* $a2 = sectors * 2048 bytes */
    bnez    $a3, .Lloop              /* If LBA != 0, reuse persisted key */
    add     $a2, $v1, $a2            /* Delay slot: $a2 = buf_end */
    lbu     $t3, 0($v1)              /* LBA == 0: capture key = buf[0] */
.Lloop:
    lb      $t1, 0($v1)              /* Load logo byte */
    addi    $v1, $v1, 1              /* Advance pointer */
    xor     $t1, $t1, $t3            /* Unscramble byte ^= key */
    bne     $a2, $v1, .Lloop         /* Loop until buf_end */
    sb      $t1, -1($v1)             /* Delay slot: store unscrambled byte */
.Ldone:
    jr      $ra                      /* Return to CDVDMAN */
    sb      $t3, 0x07CA($zero)       /* Delay slot: persist key for next sector read */
