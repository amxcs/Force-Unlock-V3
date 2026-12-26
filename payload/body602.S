/* Force Unlock V3 -- MechaCon 6.02/6.03 SHRUNK sender + Open-Lid DVD-Video + 16-B LBA-10 CD (180/184 B).
 *
 * Measured via 309_MechaScmdRate602 on SCPH-70004 (MechaCon 6.02/6.03):
 *   - prefill=8  has a narrow window (fails at 16 and 20 cyc/B)
 *   - prefill=12 widens the 0-drain window to 16..20 cyc/B!
 *
 * Slots:
 *   0x000362F8 = sender_entry | 1   (S41 sender, prefill=12, NO b.+2, 18/16/19 cyc/B)
 *   0x00004B98 = 0x2700DF01         (svc #1 @ 0x4B98 ; movs r7, #0 @ 0x4B9A)
 *   0x0000B570 = 0x9009200A         (CD reads LBA 10 instead of LBA 14)
 *   0x0000B604 = 0xDF007900         (ldrb r0,[r0,#4] ; svc #0 @ 0xB606 -> CD classifier)
 */
.syntax unified
.cpu arm7tdmi
.section .text

.equ S41_CMD,    0x02001C24
.equ FIFO_CTL,   0x036000D8
.equ MAGIC_INIT, 0x02000101
.equ STOCK_S41,  0x00013E15

.global body_start
body_start:
    .word   svc_stub                 /* +0x00: table[0] for svc #0 @ 0xB606 (CD) */
    .word   svc_dvd                  /* +0x04: table[1] for svc #1 @ 0x4B98 (DVD) */

/* ---------------- 16-B PS1 / PS2 CD classifier via LBA 10 TMD 0xFF (ARM) ------ */
.arm
.global svc_stub
svc_stub:
    ldr     r0, [sp], #52
    cmp     r0, #0xFF
    movne   r7, #0
    adds    pc, lr, #0x86

/* ---------------- 24-B Open-Lid DVD-Video / Closed-Lid PS2 DVD (ARM) ---------- */
.global svc_dvd
svc_dvd:
    add     sp, sp, #52              /* Reclaim 52-B sp_svc frame */
    ldr     r0, .Llit_s41_cmd        /* r0 = 0x02001C24 (shared literal) */
    ldr     r7, [r0, #-0x37C]        /* r7 = [0x020018A8] (0=OPEN LID, 0x4B=CLOSED LID) */
    cmp     r7, #0                   /* OPEN LID? (r7 is already 0 on EQ!) */
    addseq  pc, lr, #0x3E            /* OPEN LID -> 0x4BD8 (UDF / VIDEO_TS detector) */
    adds    pc, lr, #0               /* CLOSED LID -> 0x4B9A (`movs r7,#0` -> 0x4B9E PS2 DVD) */

/* ---------------- S41 sender (Thumb, prefill=12, NO b.+2, 18/16/19 cyc/B) ----- */
.thumb
.thumb_func
.global sender_entry
sender_entry:
    ldr     r3, .Llit_s41_cmd
    ldr     r1, [r3]
    ldr     r0, .Llit_magic
    subs    r1, r1, r0
    bne     refuse
    adds    r0, #0xFF                /* r0 = 0x02000200 */
    ldr     r0, [r0, #0x20]          /* LID_WORD [0x02000220] */
    lsls    r0, r0, #25
    bmi     is_init
refuse:
    ldr     r3, .Llit_stock_s41
    bx      r3

is_init:
    adds    r4, #1
    cmp     r4, #2
    bne     refuse

    movs    r2, #0x82
    lsls    r2, #4
    strh    r2, [r3, #2]

    ldr     r0, .Llit_fifo
    ldr     r3, [r3, #8]
    adds    r3, #0x44

    /* prefill 12 B (r2 = 0..11) with BUSY held (measured 16..20 cyc/B window on 6.02!) */
    movs    r2, #0
.Lpre:
    ldrb    r1, [r3, r2]
    strb    r1, [r0, #1]
    adds    r2, #1
    cmp     r2, #12
    blo     .Lpre

    /* clear BUSY (bit 7 is always 1 during S41 -> subs #0x80 saves 2 B) */
    ldrb    r1, [r0]
    subs    r1, #0x80
    strb    r1, [r0]

    /* merged strb-first loop for bytes 12..115 (NO b .+2! 18 / 16 / 19 cyc/B) */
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

    /* 32-B ReadKey RAM latch: NVM 328..343 (0x02001638) -> 0x020018A8 */
    movs    r0, #0x83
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
frame_ret_lit:   .word 0x001FFC90
.Llit_s41_cmd:   .word S41_CMD
.Llit_magic:     .word MAGIC_INIT
.Llit_stock_s41: .word STOCK_S41
.Llit_fifo:      .word FIFO_CTL
