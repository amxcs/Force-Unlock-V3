/* Thumb activation stub uploaded to 0x02003900 by FU3.ELF via mode-0 safe ram_poke,
 * then called via ram_call(0x02003901).
 *
 *   1. Unlocks 0x03880050 (0xE669, 0xCF7E)
 *   2. Programs Slot 0 (0x03880000): 0x00035DA8 -> 0x02003641 (res_s41_entry | 1)
 *   3. Writes table[0] @ 0x02002E4C = 0x02003600 (svc_stub in free SRAM)
 *   4. Programs Slot 3 (0x03880030): 0x0000B4A0 -> 0xDF007900 (PS1/PS2 CD svc #0)
 *   5. Locks 0x03880050 (0x78C7, 0xF6D7)
 *   6. Copies full 32-B ReadKey Entry 1 & 2 (0x0200163C -> 0x020018A0)
 *   7. Clears S41_CMD = 0 and tail-calls STOCK_S41 (0x00013C35) for a clean IOP reply!
 */
.syntax unified
.cpu arm7tdmi
.thumb
.thumb_func

.section .stub_activate600, "ax"
.global stub_activate600
stub_activate600:
    /* 1. Unlock 0x03880050 (0xE669, 0xCF7E) */
    ldr     r3, .La_patch_base       /* 0x03880000 */
    movs    r2, r3
    adds    r2, #0x50                /* r2 = 0x03880050 (lock reg) */
    ldr     r0, .La_u1
    strh    r0, [r2, #0]
    ldr     r0, .La_u2
    strh    r0, [r2, #0]

    /* 2. Slot 0 (0x03880000): 0x00035DA8 -> 0x02003641 */
    movs    r0, #0
    strb    r0, [r3, #0]
    ldr     r1, .La_s0_addr
    ldr     r2, .La_s0_val
    str     r1, [r3, #4]
    str     r2, [r3, #8]
    movs    r0, #1
    strb    r0, [r3, #0]

    /* 3. table[0] @ 0x02002E4C = 0x02003600 (svc_stub) */
    ldr     r1, .La_tbl0
    ldr     r2, .La_svc
    str     r2, [r1]

    /* 4. Slot 3 (0x03880030): 0x0000B4A0 -> 0xDF007900 (PS1/PS2 CD!) */
    adds    r3, #0x30                /* r3 = 0x03880030 */
    movs    r0, #0
    strb    r0, [r3, #0]
    ldr     r1, .La_s3_addr
    ldr     r2, .La_s3_val
    str     r1, [r3, #4]
    str     r2, [r3, #8]
    movs    r0, #1
    strb    r0, [r3, #0]

    /* 5. Lock 0x03880050 (0x78C7, 0xF6D7) */
    adds    r3, #0x20                /* r3 = 0x03880050 */
    ldr     r0, .La_l1
    strh    r0, [r3, #0]
    ldr     r0, .La_l2
    strh    r0, [r3, #0]

    /* 6. Write full 32-B ReadKey Entry 1 & 2 directly from embedded table -> 0x020018A0! */
    adr     r1, .La_latch328
    ldr     r2, .La_rk_dst
    movs    r0, #32
.La_rk:
    subs    r0, #4
    ldr     r3, [r1, r0]
    str     r3, [r2, r0]
    bne     .La_rk

    /* 7. Clear S41_CMD = 0 and jump to STOCK_S41 (clean IOP reply, no FIFO code!) */
    ldr     r3, .La_s41
    str     r0, [r3]                 /* r0 == 0! */
    ldr     r3, .La_stock
    bx      r3

.balign 4
.La_patch_base: .word 0x03880000
.La_u1:         .word 0x0000E669
.La_u2:         .word 0x0000CF7E
.La_l1:         .word 0x000078C7
.La_l2:         .word 0x0000F6D7
.La_s0_addr:    .word 0x00035DA8
.La_s0_val:     .word 0x02003641
.La_tbl0:       .word 0x02002E4C
.La_svc:        .word 0x02003600
.La_s3_addr:    .word 0x0000B4A0
.La_s3_val:     .word 0xDF007900
.La_rk_dst:     .word 0x020018A0
.La_s41:        .word 0x02001C1C
.La_stock:      .word 0x00013C35
.balign 4
.La_latch328:
    .word 0x0000004B, 0x000010D1, 0x399169B3, 0x000001ED   /* Entry 1: Clean PS2 DVD */
    .word 0x0000004B, 0x00001056, 0x00000000, 0x0000034C   /* Entry 2: Clean PS2 CD  */
