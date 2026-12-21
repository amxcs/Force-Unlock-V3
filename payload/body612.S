/* Force Unlock V3 (MechaCon 6.12 / SCPH-9000x) -- 184/184 B exact, LID_GUARD kept:
 *   +0x00 (  4 B): table[0] -> svc_stub (for svc #0 at 0x0000BA32)
 *   +0x04 ( 48 B): svc_stub (ARM, 0 literals) -- sets CD buffer byte offset = 0x24
 *                  (raw+0x24 = user+0x0C in LBA 4), reads "ce" from 0x03600034/35
 *                  (PS1 -> r0=1, PS2 CD -> r0=0), returns to 0x0000BABE (+0x8A).
 *   +0x34 (132 B): sender_entry (Thumb) -- S41 handler for 6.12
 *                  (LID_GUARD + BUSY clear + PACE=2 + Task-3 r4 Reset +
 *                  32-B ReadKey RAM latch 0x02001724 -> 0x020019CC).
 */
.syntax unified
.cpu arm7tdmi
.section .text

.equ LID_WORD,   0x02000224
.equ S41_CMD,    0x02001D48
.equ FIFO_CTL,   0x036000D8
.equ MAGIC_INIT, 0x02000101

.global body_start
body_start:
    .word svc_stub              /* +0x00: table[0] for ROM SVC dispatcher (0x377B4) */

/* ---------------- PS1 / PS2 CD classifier via LBA 4 raw+0x24 (ARM, 48 B) ---------------- */
.arm
.global svc_stub
svc_stub:
    mov   r1, #0x03600000       /* CD DSP MMIO base (valid ARM immediate, 0 literals) */
    mov   r0, #0x24             /* raw+0x24 = user+0x0C ("ce" of "Licensed  by" in LBA 4) */
    strb  r0, [r1, #0x89]       /* set CD buffer byte offset = 0x0024 ([+8] is already 0) */
    ldrb  r2, [r1, #0x34]       /* raw+0x25 = 'e' (0x65) */
    ldrb  r0, [r1, #0x35]       /* raw+0x24 = 'c' (0x63) */
    cmp   r0, #0x63             /* 'c' */
    cmpeq r2, #0x65             /* 'e' */
    movne r0, #0                /* != "ce" => PS2 CD -> r7 = 0 (PS1 keeps r7 = 1) */
    strne r0, [sp, #28]         /* update saved r7 on SVC stack */
    add   lr, lr, #0x8A         /* 0x0000BA34 + 0x8A = 0x0000BABE (Thumb epilogue) */
    pop   {r0-r12}              /* restore registers */
    movs  pc, lr                /* return to Thumb mode at 0x0000BABE */

/* ---------------- Force Unlock V3 S41 sender for 6.12 (Thumb, 132 B) ---------------- */
.thumb
.thumb_func
.global sender_entry
sender_entry:
    /* 1. LID_GUARD: if lid is open (bit 6 == 0) -> stock ROM S41 PASSTHRU */
    ldr   r0, =LID_WORD
    ldr   r0, [r0]
    lsls  r0, r0, #25
    bpl   refuse

    /* 2. S41_CMD dispatcher: only 0x02000101 (MAGIC_INIT) enters is_init */
    ldr   r3, =S41_CMD
    ldr   r1, [r3]
    ldr   r0, =MAGIC_INIT
    subs  r1, r1, r0
    beq   is_init
refuse:
    ldr   r3, =0x00014409       /* stock ROM 6.12 S41 handler | 1 */
    bx    r3

is_init:
    /* r1 == 0; r4 is shot_cnt (Task 3 resets r4=0 on COLD boot and hardware Reset) */
    adds  r4, #1
    cmp   r4, #2
    bne   refuse

    /* Configure stock S41: offset=0x20 ([+2]), blocks=8 ([+3]) => 0x0820 */
    movs  r2, #0x82
    lsls  r2, #4
    strh  r2, [r3, #2]

    ldr   r0, =FIFO_CTL
    ldr   r3, [r3, #8]          /* r3 = 0x02001744 (stored by ROM 6.12 S40 at [S41_CMD+8]) */
    adds  r3, #0x54             /* r3 = 0x02001798 (stage1 inside B2..B9 window) */

    /* 3. Stream 116 B: r2 = -16..99; BUSY clear after byte 11 (r2==-5); PACE=2 */
    movs  r2, #16
    negs  r2, r2
.Lloop:
    cmp   r2, #52
    blo   .Llo
    cmp   r2, #96
    blt   .Ltx
    adr   r1, frame_ret_lit
    subs  r1, #96
    ldrb  r1, [r1, r2]
    b     .Ltx
.Llo:
    ldrb  r1, [r3, r2]
.Ltx:
    strb  r1, [r0, #1]
    adds  r1, r2, #5            /* r2 == -5 => byte 11 written -> clear BUSY */
    bne   .Lnb
    ldrb  r1, [r0]
    lsls  r1, #25
    lsrs  r1, #25
    strb  r1, [r0]
.Lnb:
    movs  r1, #2                /* PACE=2 (~26 cycles/byte) */
.Lp:
    subs  r1, #1
    bne   .Lp
    adds  r2, #1
    cmp   r2, #100
    blt   .Lloop

    /* 4. Copy 32-B ReadKey RAM latch from NVM 328..343 (0x02001724) -> 0x020019CC */
    movs  r0, #0x8D
    lsls  r0, #2
    adds  r0, r3, r0            /* r0 = 0x02001798 + 0x234 = 0x020019CC */
    subs  r3, #0x74             /* r3 = 0x02001798 - 0x74  = 0x02001724 */
    movs  r2, #32
.Llatch:
    subs  r2, #4
    ldr   r1, [r3, r2]
    str   r1, [r0, r2]
    bne   .Llatch
done:
    bx    lr                    /* ROM 6.12 0x13608 ignores r0 after S41 */

    .balign 4
frame_ret_lit:
    .word 0x001FFC90
