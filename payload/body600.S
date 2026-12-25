/* Force Unlock V3 -- MechaCon 6.00 FAST SPLIT-LOOP body + 16-B LBA-1 CD classifier (184/184 B).
 *
 *  - svc_stub (16 B ARM @ 0x02002E50):
 *    ROM 0xB414 = 0x90092001 reads LBA 1 (all 0x00 on PS1 CD, non-zero 0x8D on PS2 CD).
 *    ROM 0xB47A..0xB49C reads 24 bytes from raw+0x80 (user+0x68..0x7F); the final
 *    `ldrb r1, [r0, #5]` at 0xB496 leaves user+0x7E in r1, and the 6.00 SWI dispatcher
 *    (0x35588..0x355B4) preserves r1 on entry to svc_stub.
 *    6.00 polarity: 0xB3E0 initializes r7=0 (PS1); non-zero sets r7=1 (PS2 CD).
 *  - sender_entry (Thumb @ 0x02002E60):
 *    Exact original working FAST17Z timing: separate .Lpre (8-B prefill while BUSY
 *    is held), clear BUSY, then exact 17 cyc/B .Ls1 (8..67), .Lfill (68..111, zero
 *    filler), .Lret (112..115, 0x001FFC90), and 32-B ReadKey RAM latch copy.
 */
.syntax unified
.cpu arm7tdmi
.section .text

.equ S41_CMD,    0x02001C1C
.equ FIFO_CTL,   0x036000D8
.equ MAGIC_INIT, 0x02000101
.equ STOCK_S41,  0x00013C35

.global body_start
body_start:
    .word   svc_stub

/* ---------------- 16-B PS1 / PS2 CD classifier via LBA 1 zero check (ARM) ---------------- */
.arm
.global svc_stub
svc_stub:
    add     sp, sp, #52              /* Reclaim 52-B sp_svc frame (r4-r12 unbanked) */
    cmp     r1, #0                   /* r1 = LBA 1 user+0x7E (0x00 => PS1, !=0 => PS2 CD) */
    movne   r7, #1                   /* PS2 CD => r7 = 1; PS1 keeps r7 = 0 */
    adds    pc, lr, #0x7E            /* Atomic SPSR_svc->CPSR (T=1) -> 0x0000B51E */

/* ---------------- Force Unlock V3 S41 fast split-loop sender (Thumb) ---------------- */
.thumb
.thumb_func
.global sender_entry
sender_entry:
    /* 1. S41_CMD + LID_GUARD (LID_WORD = MAGIC_INIT + 0xFF + 0x28 = 0x02000228) */
    ldr     r3, .Llit_s41_cmd
    ldr     r1, [r3]
    ldr     r0, .Llit_magic
    subs    r1, r1, r0
    bne     refuse
    adds    r0, #0xFF                /* r0 = 0x02000200 */
    ldr     r0, [r0, #0x28]          /* LID_WORD [0x02000228] */
    lsls    r0, r0, #25              /* bit 6 (closed) -> N */
    bmi     is_init
refuse:
    ldr     r3, .Llit_stock_s41
    bx      r3

is_init:
    /* r4 = shot_cnt (Task 4 resets r4=0 on COLD boot and hardware Reset) */
    adds    r4, #1
    cmp     r4, #2
    bne     refuse

    /* Stock S41: offset=0x20 ([+2]), blocks=8 ([+3]) => 0x0820 */
    movs    r2, #0x82
    lsls    r2, #4
    strh    r2, [r3, #2]

    ldr     r0, .Llit_fifo
    ldr     r3, [r3, #8]             /* r3 = 0x0200165C (window) */
    adds    r3, #0x44                /* r3 = 0x020016A0 (stream[0]; stage1 at +16 = +0x54) */

    /* 3a. Prefill 12 B (r2 = 0..11) with BUSY held (301b measured 144/144 @ 18-19 cyc/B) */
    movs    r2, #0
.Lpre:
    ldrb    r1, [r3, r2]
    strb    r1, [r0, #1]
    adds    r2, #1
    cmp     r2, #12
    blo     .Lpre

    /* Clear BUSY (bit 7 of FIFO_CTL) so EECONF begins reading */
    ldrb    r1, [r0]
    subs    r1, #0x80
    strb    r1, [r0]

    /* 3b. Exact proven 6.02 (1c0f2942) strb-first loop for bytes 12..115: 18 / 16 / 19 cyc/B */
.Lloop:
    movs    r1, #0                   /* 1 */
    cmp     r2, #0x44                /* 1: r2 < 68 -> stream[12..67] */
    bhs     .Lhi                     /* 1 NT (12..67), 3 T (68..115) */
    ldrb    r1, [r3, r2]             /* 3 */
    strb    r1, [r0, #1]             /* 2 */
    nop                              /* 1 */
    nop                              /* 1 */
    b       .Lend                    /* 3 => 12..67 = 18 cyc/B */
.Lhi:
    cmp     r2, #0x70                /* 1: r2 < 112 -> zero[68..111] */
    blo     .Lemit                   /* 3 T (68..111), 1 NT (112..115) */
    adr     r1, frame_ret_lit        /* 1 */
    subs    r1, #0x70                /* 1 */
    ldrb    r1, [r1, r2]             /* 3 */
.Lemit:
    strb    r1, [r0, #1]             /* 2 */
.Lend:
    adds    r2, #1                   /* 1 */
    cmp     r2, #0x74                /* 1 */
    blo     .Lloop                   /* 3 => 18 / 16 / 19 cyc/B */

    /* 4. Copy 32-B ReadKey RAM latch from NVM 328..343 (0x0200163C) -> 0x020018A0 */
    movs    r0, #0x80
    lsls    r0, #2
    adds    r0, r3, r0
    subs    r3, #0x64
    movs    r2, #32
.Llatch:
    subs    r2, #4
    ldr     r1, [r3, r2]
    str     r1, [r0, r2]
    bne     .Llatch
    bx      lr

    .balign 4
frame_ret_lit:
    .word   0x001FFC90               /* 2.00E/2.20E real IOP boot stack */
.Llit_s41_cmd:
    .word   S41_CMD
.Llit_magic:
    .word   MAGIC_INIT
.Llit_stock_s41:
    .word   STOCK_S41
.Llit_fifo:
    .word   FIFO_CTL
