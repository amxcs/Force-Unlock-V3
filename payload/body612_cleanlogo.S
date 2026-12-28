/* Force Unlock V3 -- MechaCon 6.12 Clean PS2LOGO (Exp) body (184 / 184 B)
 *   - table[0]     (  4 B @ 0x02002F48): svc_stub (0x02002F4C)
 *   - svc_stub     ( 16 B @ 0x02002F4C): ARM Variant B LBA-10 TMD 0xFF CD classifier
 *   - sender_entry (164 B @ 0x02002F5C): Dual-trigger S41 sender (OSDCNF + EELOADCNF)
 *                                        + 16-B ReadKey latch (Entry 1)
 *
 * State machine (r4):
 *   - r4 == 0 -> 1: refuse (OSDCNF 1st S41)
 *   - r4 == 1 -> 2: FIRE OSDCNF (frame_ret = 0x001FFC90, B2..B9, 16-B ReadKey latch)
 *   - r4 == 2 -> 3: ALWAYS refuse (OSDSYS sceCdReadConfig, even if PS2 disc is spun up)
 *   - r4 == 3:      if signed disc_type [0x020000DC] >= 0x12 (PS2 CD/DVD):
 *                     r4 -> 4, FIRE EELOADCNF (frame_ret = 0x001FFD08, B10..B13)
 *                   else (NoDisc 0xFF, PS1, DVD-V, FMCB):
 *                     refuse and keep r4 == 3
 *   - r4 >= 4:      refuse
 *
 *   Slot 0: 0x00038028 = 0x02002F5D  (sender_entry | 1)
 *   Slot 1: 0x00004ECC = 0xE7A8BC01  (pop {r0}; b #0x4E22)
 *   Slot 2: 0x0000B9A0 = 0x9009200A  (movs r0, #10; str r0, [sp, #0x24])
 *   Slot 3: 0x0000BA34 = 0xDF007900  (ldrb r0, [r0, #4]; svc #0 @ 0xBA36 -> 0xBABE)
 */
.syntax unified
.cpu arm7tdmi
.section .text

.equ S41_CMD,       0x02001D48
.equ MAGIC_INIT,    0x02000101
.equ ROM_S41,       0x00014409
.equ FIFO_CTL,      0x036000D8
.equ EE_PTR_LO,     0x24
.equ READKEY_WORD2, 0x399169B3

.global body_start
body_start:
    .word   svc_stub

.arm
.global svc_stub
svc_stub:
    ldr     r0, [sp], #52            /* Pop caller r0 (LBA 10 raw+0x99); sp_svc += 52 */
    cmp     r0, #0xFF                /* 0xFF => PS1 TMD; PS2 CD keys are <= 0xFD (or 0x00) */
    movne   r7, #0                   /* != 0xFF => PS2 CD (0); PS1 keeps r7 = 1 */
    adds    pc, lr, #0x86            /* Atomic SPSR_svc->CPSR (T=1) -> 0x0000BABE */

.thumb
.thumb_func
.global sender_entry
sender_entry:
    ldr     r3, .Llit_s41_cmd
    ldr     r1, [r3]
    ldr     r0, .Llit_magic
    subs    r1, r1, r0               /* Z=1 & r1=0 on exact match */
    bne     .Lrefuse
    subs    r0, #0x25                /* r0 = 0x020000DC (disc_type) */
    ldrsb   r2, [r0, r1]             /* Signed disc_type (rejects 0x80..0xFF e.g. 0xFF NoDisc) */
    adds    r0, #0xE4                /* r0 = 0x020001C0 */
    ldr     r0, [r0, #0x64]          /* Read LID_WORD [0x02000224] */
    lsls    r0, r0, #25              /* Bit 6 (lid closed) -> N flag */
    bmi     .Lis_init
.Lrefuse:
    ldr     r3, .Llit_rom_s41
    bx      r3

.Lis_init:
    cmp     r4, #3
    bhi     .Lrefuse                 /* r4 >= 4: done */
    bcc     .Losd_path               /* r4 == 0, 1, 2 */
    cmp     r2, #0x12                /* r4 == 3: require PS2 CD (0x12) or PS2 DVD (0x14) */
    blt     .Lrefuse                 /* Keep r4 == 3 for FMCB / NoDisc / PS1 */
    movs    r2, #EE_PTR_LO           /* Redirect S41_CMD+8 low byte to B10..B13 (EELOADCNF) */
    strb    r2, [r3, #8]
    b       .Linc_r4
.Losd_path:
    movs    r1, #0x20                /* OSDCNF offset adjust */
.Linc_r4:
    adds    r4, #1
    lsrs    r2, r4, #1               /* Odd r4 (1 or 3) -> C=1 -> refuse; even (2 or 4) -> fire */
    bcs     .Lrefuse

    strb    r1, [r3, #2]             /* Patch S41_CMD+2..3 for FIFO reply framing */
    strb    r3, [r3, #3]
    ldr     r3, [r3, #8]
    adds    r3, #0x64
    subs    r3, r3, r1               /* r3 = window base (OSDCNF or EELOADCNF) */

    lsls    r2, r1, #1               /* Runtime-patch B5+4 (0x40) & B7+4 (0x60) */
    strb    r2, [r3, #0x10]
    adds    r2, r2, r1
    movs    r1, #0x30
    strb    r2, [r3, r1]

    /* Synthesize 16-B ReadKey latch (Entry 1) at window + 0x244 */
    movs    r0, #0x91
    lsls    r0, r0, #2
    adds    r0, r3, r0
    movs    r1, #0x4B
    str     r1, [r0, #0]
    ldrh    r1, [r3, #8]             /* 0x104A stored in B4+12..13 */
    str     r1, [r0, #4]
    ldr     r1, .Llit_rk_w2
    str     r1, [r0, #8]
    adr     r2, .Lbx_lr
    ldrh    r1, [r2, #2]             /* 0x01ED stored right after bx lr */
    str     r1, [r0, #12]

    /* Stream 116 bytes to IOP FIFO (bytes 0..111 from window, 112..115 = frame_ret) */
    ldr     r0, .Llit_fifo
    movs    r2, #0
.Lloop:
    cmp     r2, #112
    bne     .Ltx
    adr     r3, .Llit_s41_cmd        /* Base for read-only frame_ret table */
    lsls    r1, r4, #2               /* r4==2 -> +8 (0x001FFC90); r4==4 -> +16 (0x001FFD08) */
    adds    r3, r3, r1
    subs    r3, #112
.Ltx:
    ldrb    r1, [r3, r2]
    strb    r1, [r0, #1]
    cmp     r2, #11
    bne     .Lnb
    strb    r2, [r0, #0]
.Lnb:
    movs    r1, #2
.Lp:
    subs    r1, #1
    bne     .Lp
    adds    r2, #1
    cmp     r2, #116
    blo     .Lloop

.Lbx_lr:
    bx      lr
    .hword  0x01ED                   /* ReadKey Entry 1 word 3 */

.balign 4
.Llit_s41_cmd:
    .word   S41_CMD                  /* +0 */
.Llit_magic:
    .word   MAGIC_INIT               /* +4 */
.Llit_fr_osd:
    .word   0x001FFC90               /* +8  (r4 == 2, OSDCNF) */
.Llit_rom_s41:
    .word   ROM_S41                  /* +12 */
.Llit_fr_ee:
    .word   0x001FFD08               /* +16 (r4 == 4, EELOADCNF) */
.Llit_fifo:
    .word   FIFO_CTL                 /* +20 */
.Llit_rk_w2:
    .word   READKEY_WORD2            /* +24 */
