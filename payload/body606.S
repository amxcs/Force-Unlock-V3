/* Force Unlock V3 -- MechaCon 6.06 Variant B optimized body (16-B LBA-10 TMD CD, 144 B)
 *   - table[0]     (  4 B @ 0x02002E74): svc_stub (0x02002E78)
 *   - svc_stub     ( 16 B @ 0x02002E78): ARM Variant B LBA-10 TMD 0xFF CD classifier
 *   - sender_entry (124 B @ 0x02002E88): Thumb S41 sender + 32-B ReadKey latch
 *   Slot 0: 0x00037190 = 0x02002E89  (sender_entry | 1)
 *   Slot 1: 0x00004ED0 = 0xE7A8BC01  (pop {r0}; b #0x4E26)
 *   Slot 2: 0x0000B9AC = 0x9009200A  (movs r0, #10; str r0, [sp, #0x24])
 *   Slot 3: 0x0000BA40 = 0xDF007900  (ldrb r0, [r0, #4]; svc #0 @ 0xBA42 -> 0xBACA)
 */
.syntax unified
.cpu arm7tdmi
.section .text

.equ S41_CMD,    0x02001C74
.equ MAGIC_INIT, 0x02000101
.equ ROM_S41,    0x000143D1
.equ FIFO_CTL,   0x036000D8

.global body_start
body_start:
    .word   svc_stub

.arm
.global svc_stub
svc_stub:
    ldr     r0, [sp], #52            /* Pop caller r0 (LBA 10 raw+0x99); sp_svc += 52 */
    cmp     r0, #0xFF                /* 0xFF => PS1 TMD; PS2 CD keys are <= 0xFD (or 0x00) */
    movne   r7, #0                   /* != 0xFF => PS2 CD (0); PS1 keeps r7 = 1 */
    adds    pc, lr, #0x86            /* Atomic SPSR_svc->CPSR (T=1) -> 0x0000BACA */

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
