/* Force Unlock V3 -- MechaCon 6.04 (SCPH-7000x, CXR716080-103GG, BIOS 2.00)
 * Body size: 168 / 184 B (16 B free)
 *   - table[0]     (  4 B @ 0x02002E70): svc_stub (0x02002E74)
 *   - svc_stub     ( 32 B @ 0x02002E74): ARM Variant B2 LBA-4 "ce" CD classifier
 *   - sender_entry (132 B @ 0x02002E94): Thumb prefill=12, NO b.+2, 18/16/19 cyc/B
 *     (real IOP CXD9796GP timing proven on 6.00 & 6.02 SCPH-7000x)
 *
 * Hardware ROM Patch Slots:
 *   Slot 0: 0x00036DF8 = 0x02002E95  (sender_entry | 1; stock S41 = 0x000141B5)
 *   Slot 1: 0x00004EBC = 0xE7A8BC01  (pop {r0}; b #0x4E12 -- 0-B automatic DVD-Video / FreeDVDBoot)
 *   Slot 2: 0x0000B868 = 0x90092004  (CD classifier reads LBA 4 instead of LBA 14)
 *   Slot 3: 0x0000B8FC = 0xAB00DF00  (svc #0 @ 0xB8FC after ldr r0,=0x03600030; add r3,sp,#0)
 */
.syntax unified
.cpu arm7tdmi
.section .text

.equ S41_CMD,    0x02001C70
.equ FIFO_CTL,   0x036000D8
.equ MAGIC_INIT, 0x02000101
.equ STOCK_S41,  0x000141B5

.global body_start
body_start:
    .word   svc_stub

/* ---------------- 32-B PS1 / PS2 CD classifier via LBA 4 "ce" (ARM) ---------- */
.arm
.global svc_stub
svc_stub:
    ldr     r1, [sp], #52            /* r1 = caller r0 (0x03600030); sp_svc += 52 */
    mov     r0, #0x24                /* raw+0x24 = user+0x0C ("ce" in LBA 4) */
    strb    r0, [r1, #0x59]          /* [0x03600089] = 0x24 */
    ldrh    r0, [r1, #0x04]          /* Read 16-bit FIFO 0x03600034..35 (0x6365) */
    eor     r0, r0, #0x6300          /* Fold 'c' */
    cmp     r0, #0x65                /* Verify 'e' */
    movne   r7, #0                   /* != "ce" => PS2 CD (0); PS1 keeps r7 = 1 */
    adds    pc, lr, #0x88            /* Atomic SPSR_svc->CPSR (T=1) -> 0x0000B986 */

/* ---------------- 132-B S41 sender (Thumb, prefill=12, 18/16/19 cyc/B) ------- */
.thumb
.thumb_func
.global sender_entry
sender_entry:
    /* 1. S41_CMD + LID_GUARD (LID_WORD = MAGIC_INIT + 0xFF + 0x24 = 0x02000224) */
    ldr     r3, .Llit_s41_cmd
    ldr     r1, [r3]
    ldr     r0, .Llit_magic
    subs    r1, r1, r0
    bne     refuse
    adds    r0, #0xFF                /* r0 = 0x02000200 */
    ldr     r0, [r0, #0x24]          /* LID_WORD [0x02000224] */
    lsls    r0, r0, #25              /* bit 6 (closed) -> N */
    bmi     is_init
refuse:
    ldr     r3, .Llit_stock_s41
    bx      r3

is_init:
    /* r4 = shot_cnt (SCMD dispatcher resets r4=0 on COLD boot and Reset) */
    adds    r4, #1
    cmp     r4, #2
    bne     refuse

    /* Stock S41: offset=0x20 ([+2]), blocks=8 ([+3]) => 0x0820 */
    movs    r2, #0x82
    lsls    r2, #4
    strh    r2, [r3, #2]

    ldr     r0, .Llit_fifo
    ldr     r3, [r3, #8]             /* r3 = 0x0200166C (WINDOW) */
    adds    r3, #0x44                /* r3 = 0x020016B0 (stream[0]; stage1 at +16) */

    /* 3a. Prefill 12 B (r2 = 0..11) with BUSY held (real IOP 16..20 cyc/B window) */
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

    /* 3b. Proven 6.00/6.02 strb-first loop for bytes 12..115: 18 / 16 / 19 cyc/B */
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

    /* 4. Copy 32-B ReadKey RAM latch: NVM 328..343 (0x0200164C) -> 0x020018F4 */
    movs    r0, #0x91
    lsls    r0, #2                   /* r0 = 0x244; 0x020016B0 + 0x244 = 0x020018F4 */
    adds    r0, r3, r0
    subs    r3, #0x64                /* r3 = 0x020016B0 - 0x64 = 0x0200164C */
    movs    r2, #32
.Llatch:
    subs    r2, #4
    ldr     r1, [r3, r2]
    str     r1, [r0, r2]
    bne     .Llatch
    bx      lr

    .balign 4
frame_ret_lit:   .word 0x001FFC90    /* 2.00E/2.20E real IOP boot stack */
.Llit_s41_cmd:   .word S41_CMD
.Llit_magic:     .word MAGIC_INIT
.Llit_stock_s41: .word STOCK_S41
.Llit_fifo:      .word FIFO_CTL
