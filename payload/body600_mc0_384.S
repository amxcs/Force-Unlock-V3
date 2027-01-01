/* Force Unlock V3 -- MechaCon 6.00 384-B MC0 Boot ("mc0:FU3.ELF" + 100% DVD-Video intact!)
 *
 *   - 0 bytes written to NVM 280..311 (DVD Player config stays 100% untouched!)
 *   - NVM 328..343 keeps standard 32-B ReadKey Entry 1 latch (no RAM synthesis needed -> saves 34 B!)
 *   - Slot 0: 0x00035DA8 -> 0x02002E4D (sender_entry | 1)
 *   - Slot 1: 0x00025678 -> 0x30002082 (100% factory Sony 6.00 patch preserved!)
 *   - Slot 2: 0x00004E80 -> 0xE7DBD00F (DVD unlock preserved in NVM!)
 *   - Slot 3: free (0)
 *   - stage1 (52 B) lives right inside this 184-B body (no mode-0 checksums needed on stage1!)
 *   - Reads 8 blocks (offset=2, blocks=8 => 0x0820: B2..B9 = 128 B) into IOP 0x00000600..0x0000067F
 *     and registers _entry @ 0x00000600.
 */
.syntax unified
.cpu arm7tdmi
.section .text

.equ S41_CMD,       0x02001C1C
.equ FIFO_CTL,      0x036000D8
.equ MAGIC_INIT,    0x02000101
.equ STOCK_S41,     0x00013C35

.thumb
.thumb_func
.global sender_entry
sender_entry:
    ldr     r3, .Llit_s41_cmd
    ldr     r1, [r3]
    ldr     r0, .Llit_magic
    subs    r1, r1, r0               /* Z=1 & r1=0 on exact match */
    bne     refuse
    adds    r0, #0xFF                /* r0 = 0x02000200 */
    ldr     r0, [r0, #0x28]          /* LID_WORD [0x02000228] */
    lsls    r0, r0, #25              /* bit 6 (closed) -> N */
    bmi     is_init
refuse:
    ldrb    r0, [r3, #0]             /* [S41_CMD+0]: 0x03 ONLY during OpenConfig(write)! */
    cmp     r0, #3
    bne     .Lstock
    ldr     r2, [r3, #8]             /* WINDOW (0x0200165C): {addr, val, ..., mode0_csum} */
    ldmia   r2!, {r0, r1}            /* r0 = addr (bit0=0: write32, bit0=1: Thumb call), r1 = val */
    lsrs    r2, r0, #1
    bcs     .Lcall
    str     r1, [r0]                 /* *(u32 *)addr = val */
    movs    r0, #0
    str     r0, [r3]                 /* clear S41_CMD = 0 -> .Lstock replies cleanly to IOP! */
.Lstock:
    ldr     r3, .Llit_stock_s41
    bx      r3
.Lcall:
    bx      r0                       /* Thumb call to uploaded SRAM routine (0x02003901) */

is_init:
    adds    r4, #1
    cmp     r4, #2
    bne     refuse

    /* S41 setup: byte_offset=0x20 ([+2]), blocks=8 ([+3]) => 0x0820 (B2..B9 = 128 B, exact stock WINDOW 0x0200165C!) */
    movs    r2, #0x82
    lsls    r2, #4                   /* r2 = 0x0820 */
    strh    r2, [r3, #2]

    ldr     r0, .Llit_fifo
    adr     r3, .Llit_s41_cmd        /* r3 = stage1_mips - 16 so stream[16..67] = stage1_mips[0..51]! */

    /* 3a. Prefill 12 B (r2 = 0..11) with BUSY held (exact 314 timing; r3[11] == 0x00 -> leaves r1 == 0!) */
    movs    r2, #0
.Lpre:
    ldrb    r1, [r3, r2]
    strb    r1, [r0, #1]
    adds    r2, #1
    cmp     r2, #12
    blo     .Lpre

    /* Clear BUSY (bit 7 of FIFO_CTL): r1 == r3[11] == 0x00! */
    strb    r1, [r0]

    /* 3b. Exact proven 6.00 FAST17Z loop for bytes 12..115 (18 / 16 / 19 cyc/B, identical to 314!) */
.Lloop:
    movs    r1, #0
    cmp     r2, #0x44
    bhs     .Lhi
    ldrb    r1, [r3, r2]             /* stream[12..15]=literals, stream[16..67]=stage1_mips[0..51] */
    strb    r1, [r0, #1]
    nop
    nop
    b       .Lend
.Lhi:
    cmp     r2, #0x70
    blo     .Lemit
    adr     r1, frame_ret_lit
    subs    r1, #0x70
    ldrb    r1, [r1, r2]
.Lemit:
    strb    r1, [r0, #1]
.Lend:
    adds    r2, #1
    cmp     r2, #0x74
    blo     .Lloop

    bx      lr

.balign 4
frame_ret_lit:
    .word   0x001FFC90
.Llit_s41_cmd:
    .word   S41_CMD
.Llit_magic:
    .word   MAGIC_INIT
.Llit_stock_s41:
    .word   STOCK_S41
.Llit_fifo:
    .word   FIFO_CTL

/* 52-B IOP stage1 (MIPS R3000 LE): reads 8 blocks (B2..B9 = 128 B) into IOP 0x00000600..0x0000067F,
 * then calls RegisterEntry(0x00000600, 0x3203) and jumps to 0x0000ADB0. */
.balign 4
stage1_mips:
    .word   0x24070600               /* addiu $a3, $zero, 0x600         */
    .word   0x27BDFF80               /* addiu $sp, $sp, -0x80           */
    .word   0x34040041               /* ori   $a0, $zero, 0x41  <- loop */
    .word   0x0C002A8C               /* jal   0x0000AA30 (ReadConfig)   */
    .word   0x00003021               /* move  $a2, $zero                */
    .word   0x24E70010               /* addiu $a3, $a3, 16              */
    .word   0x30F6007F               /* andi  $s6, $a3, 0x7F (8 blocks) */
    .word   0x1EC0FFFA               /* bgtz  $s6, -6 (to ori $a0,0x41) */
    .word   0x24E4FF80               /* addiu $a0, $a3, -0x80 (= 0x600) */
    .word   0x27BD0080               /* addiu $sp, $sp, +0x80           */
    .word   0x0C000733               /* jal   0x00001CCC (RegisterEntry)*/
    .word   0x24053203               /* addiu $a1, $zero, 0x3203        */
    .word   0x08002B6C               /* j     0x0000ADB0 (epilogue)     */
