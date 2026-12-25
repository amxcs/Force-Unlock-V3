/* Force Unlock V3 -- MechaCon 6.10 Variant B2 optimized body (Variant B2 ldrh, 160 B)
 * Optimizations from PATCH_OPTIMIZATION_SPEC_EN.md (Variant B1):
 *   1. ldr r1, [sp], #52               (reuses caller r0=0x03600030 + reclaims 52-B sp_svc)
 *   2. movne r7, #0 + adds pc, lr, #0x88 (in-register r7 + fused atomic Thumb return)
 *   3. Direct FIFO_CTL (0x036000D8)    (eliminates adds r0,#0xB4 and 2-B alignment pad)
 *   4. Derived LID_WORD (0x02000224) (MAGIC_INIT + 0xFF + 0x24 removes literal)
 *   5. movs r2, #0 (0..115 counter) + subs r1, #0x80 (BUSY clear) -> -4 B (160 B)
 */
.syntax unified
.cpu arm7tdmi
.section .text

.equ S41_CMD,    0x02001C74
.equ MAGIC_INIT, 0x02000101
.equ ROM_S41,    0x00014451
.equ FIFO_CTL,   0x036000D8

.global body_start
body_start:
    .word   svc_stub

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
    adds    pc, lr, #0x88            /* Atomic SPSR_svc->CPSR (T=1) -> epilogue */

.thumb
.thumb_func
.global sender_entry
sender_entry:
    ldr     r3, .Llit_s41_cmd
    ldr     r1, [r3]
    ldr     r0, .Llit_magic
    subs    r1, r1, r0               /* Z=1 & r1=0 on exact match */
    bne     .Lrefuse
    adds    r0, #0xFF                /* r0 = 0x02000200 (derived from MAGIC_INIT) */
    ldr     r0, [r0, #0x24]          /* Read LID_WORD [0x02000224] */
    lsls    r0, r0, #25              /* Bit 6 (lid closed) -> N flag */
    bmi     .Lis_init
.Lrefuse:
    ldr     r3, .Llit_rom_s41
    bx      r3

.Lis_init:
    adds    r4, #1
    cmp     r4, #2
    bne     .Lrefuse

    movs    r2, #0x82
    lsls    r2, #4
    strh    r2, [r3, #2]

    ldr     r0, .Llit_fifo           /* r0 = 0x036000D8 (direct, 0 extra insns) */
    ldr     r3, [r3, #8]
    adds    r3, #0x44

    movs    r2, #0
.Lloop:
    cmp     r2, #68
    blo     .Llo
    cmp     r2, #112
    blo     .Ltx
    adr     r1, frame_ret_lit
    subs    r1, #112
    ldrb    r1, [r1, r2]
    b       .Ltx
.Llo:
    ldrb    r1, [r3, r2]
.Ltx:
    strb    r1, [r0, #1]
    cmp     r2, #11
    bne     .Lnb
    ldrb    r1, [r0]
    subs    r1, #0x80
    strb    r1, [r0]
.Lnb:
    movs    r1, #2
.Lp:
    subs    r1, #1
    bne     .Lp
    adds    r2, #1
    cmp     r2, #116
    blo     .Lloop

    movs    r0, #0x91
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
    .word   0x001FFC90
.Llit_s41_cmd:
    .word   S41_CMD
.Llit_magic:
    .word   MAGIC_INIT
.Llit_rom_s41:
    .word   ROM_S41
.Llit_fifo:
    .word   FIFO_CTL
