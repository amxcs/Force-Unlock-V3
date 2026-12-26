/* Force Unlock V3 -- MechaCon 5.12 (SCPH-5000x, CXR706080-105GG, BIOS 1.90)
 * Body size: 152 / 184 B (32 B free)
 *   - table[0]     (  4 B @ 0x02002C90): svc_stub (0x02002C94)
 *   - svc_stub     ( 16 B @ 0x02002C94): ARM Variant B LBA-10 TMD 0xFF CD classifier
 *   - sender_entry (132 B @ 0x02002CA4): Thumb prefill=12, 18/16/19 cyc/B
 *     (real IOP CXD9796GP timing proven on 6.00 & 6.02 SCPH-7000x;
 *      BIOS 1.90 IOPBTCONF/EECONF/SIFMAN/LOADCORE are byte-identical to 2.00E,
 *      and OSDSYS 1.90 patch targets 0x002024C0 / 0x00202CD0 match 2.00E!)
 *
 * Hardware ROM Patch Slots:
 *   Slot 0: 0x00035EB0 = 0x02002CA5  (sender_entry | 1; stock S41 = 0x00014091)
 *   Slot 1: 0x00004F30 = 0xE7DBD00E  (beq #0x4F50; b #0x4EEC -- 0-B DVD-R + DVD-Video / FreeDVDBoot)
 *   Slot 2: 0x0000B890 = 0x9009200A  (CD classifier reads LBA 10 instead of LBA 14)
 *   Slot 3: 0x0000B91C = 0xDF007900  (ldrb r0,[r0,#4]; svc #0 @ 0xB91E -> svc_stub -> 0xB99A)
 *
 * Hardware Recovery Guard (Fat SCPH-5000x):
 *   0x02000228 bit 6 (0x40) = debounced Eject button (1 = released, 0 = held).
 *   Holding Eject during boot refuses S41 injection and falls back to 100% stock boot.
 */
.syntax unified
.cpu arm7tdmi
.section .text

.equ S41_CMD,    0x02001BE4
.equ FIFO_CTL,   0x036000D8
.equ MAGIC_INIT, 0x02000101
.equ STOCK_S41,  0x00014091

.global body_start
body_start:
    .word   svc_stub

/* ---------------- 16-B PS1 / PS2 CD classifier via LBA 10 TMD 0xFF (ARM) ------ */
.arm
.global svc_stub
svc_stub:
    ldr     r0, [sp], #52            /* Pop caller r0 (LBA 10 raw+0x99) & reclaim 52-B sp_svc frame */
    cmp     r0, #0xFF                /* 0xFF => PS1 TMD; PS2 CD keys are <= 0xFD (or 0x00) */
    movne   r7, #1                   /* != 0xFF => PS2 CD (1); PS1 keeps r7 = 0 */
    adds    pc, lr, #0x7A            /* Atomic SPSR_svc->CPSR (T=1) -> 0x0000B99A */

/* ---------------- 132-B S41 sender (Thumb, prefill=12, 18/16/19 cyc/B) ------- */
.thumb
.thumb_func
.global sender_entry
sender_entry:
    /* 1. S41_CMD + EJECT_GUARD (0x02000228 = MAGIC_INIT + 0xFF + 0x28) */
    ldr     r3, .Llit_s41_cmd
    ldr     r1, [r3]
    ldr     r0, .Llit_magic
    subs    r1, r1, r0
    bne     refuse
    adds    r0, #0xFF                /* r0 = 0x02000200 */
    ldr     r0, [r0, #0x28]          /* Eject button word [0x02000228] */
    lsls    r0, r0, #25              /* bit 6 (1=released, 0=held) -> N */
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
    ldr     r3, [r3, #8]             /* r3 = 0x0200164C (WINDOW) */
    adds    r3, #0x44                /* r3 = 0x02001690 (stream[0]; stage1 at +16) */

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

    /* 4. Copy 32-B ReadKey RAM latch: NVM 328..343 (0x0200162C) -> 0x02001868 */
    movs    r0, #0x76
    lsls    r0, #2                   /* r0 = 0x1D8; 0x02001690 + 0x1D8 = 0x02001868 */
    adds    r0, r3, r0
    subs    r3, #0x64                /* r3 = 0x02001690 - 0x64 = 0x0200162C */
    movs    r2, #32
.Llatch:
    subs    r2, #4
    ldr     r1, [r3, r2]
    str     r1, [r0, r2]
    bne     .Llatch
    bx      lr

    .balign 4
frame_ret_lit:   .word 0x001FFC90    /* 1.90/2.00E/2.20E real IOP boot stack */
.Llit_s41_cmd:   .word S41_CMD
.Llit_magic:     .word MAGIC_INIT
.Llit_stock_s41: .word STOCK_S41
.Llit_fifo:      .word FIFO_CTL
