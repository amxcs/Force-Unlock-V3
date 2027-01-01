/* Resident MechaCon 6.00 SRAM payload (loaded by mc0:/FU3.ELF at 0x02003600).
 *
 *   0x02003600 (40 B, ARM):   svc_stub -- LBA 4 "ce" PS1 / PS2 CD classifier (6.00 polarity: 1=PS2 CD, 0=PS1)
 *   0x0200363C ( 4 B):        skip_once flag (0 = run MC0 Boot, 1 = skip once -> Browser, then auto-clear to 0)
 *   0x02003640 (Thumb):       res_s41_entry -- Slot 0 S41 handler (ram_exec + skip_once + MC0 Boot + 32-B ReadKey)
 */
.syntax unified
.cpu arm7tdmi
.section .text

.equ S41_CMD,       0x02001C1C
.equ FIFO_CTL,      0x036000D8
.equ MAGIC_INIT,    0x02000101
.equ STOCK_S41,     0x00013C35

/* ---------------- 0x02003600: PS1/PS2 CD LBA-4 "ce" classifier trampoline (ARM, 16 B) ---------------- */
.arm
.global svc_stub
svc_stub:
    add     sp, sp, #52              /* reclaim 52-B sp_svc frame (r4-r12 unbanked) */
    ldr     lr, .Llit_svc_thumb      /* Thumb handler in free SRAM (restores I=0, T=1!) */
    movs    pc, lr                   /* atomic SPSR_svc -> CPSR + jump to .Lsvc_thumb */
.Llit_svc_thumb:
    .word   0x02003600 + (.Lsvc_thumb - svc_stub) + 1

.org 0x3C
.global skip_once
skip_once:
    .word   0x00000000               /* 0x0200363C: 1 = skip MC0 Boot once (Browser return) */

/* ---------------- 0x02003640: Resident S41 handler (Thumb) ---------------- */
.org 0x40
.thumb
.thumb_func
.global res_s41_entry
res_s41_entry:
    ldr     r3, .Llit_s41_cmd
    ldr     r1, [r3]
    ldr     r0, .Llit_magic
    subs    r1, r1, r0               /* Z=1 & r1=0 on exact match */
    beq     .Lis_init
.Lrefuse:
    /* Multi-page (>256 B) S41 read: when byte_offset wraps to 0 with remaining in [16..63] (48, 32, 16),
     * advance base += 0x100 so STOCK_S41 streams up to 64 blocks (1024 B) cleanly!
     * Stock OpenConfig always has remaining <= 4 (< 16), so never triggers on normal reads. */
    ldrb    r0, [r3, #0]
    cmp     r0, #1
    bne     .Lstock
    ldrb    r0, [r3, #2]
    cmp     r0, #0
    bne     .Lstock
    ldrb    r0, [r3, #3]
    cmp     r0, #16
    blo     .Lstock
    cmp     r0, #64
    bhs     .Lstock
    ldr     r0, [r3, #8]
    adds    r0, #0xFF
    adds    r0, #1
    str     r0, [r3, #8]
.Lstock:
    ldr     r3, .Llit_stock_s41
    bx      r3

.Lis_init:
    /* Check skip_once counter @ 0x0200363C:
     *   2 -> 1 (1st OSDCNF ReadConfig B0 after LoadExecPS2: refuse to stock S41)
     *   1 -> 0 (2nd OSDCNF ReadConfig B1 after LoadExecPS2: FIRE Skip Logo install_window_600!)
     *   0 -> normal r4 == 2 on every hardware Reset (with or without MC until cold boot!):
     *        ALSO fires Skip Logo install_window_600 (0x02003800) with B0/B1 100% synced! */
    ldr     r2, .Llit_skip_once
    ldr     r0, [r2]
    cmp     r0, #0
    beq     .Lnormal_boot
    subs    r0, #1
    str     r0, [r2]
    bne     .Lstock                  /* 2 -> 1: let stock S41 read B0! */
    b       .Lfire_win600

.Lnormal_boot:
    adds    r4, #1
    cmp     r4, #2
    bne     .Lstock

.Lfire_win600:
    /* FIRE Clean PS2LOGO + Reset BOOT.ELF payload (cleanlogo_win600 @ 0x02003800, 64 blocks = 1024 B window)! */
    movs    r2, #64
    strb    r1, [r3, #2]             /* byte_offset = 0 (r1 == 0) */
    strb    r2, [r3, #3]             /* blocks = 64 (auto-advances +0x100 at remaining==48, 32, 16!) */
    ldr     r2, .Llit_win600         /* 0x02003800 */
    str     r2, [r3, #8]             /* [S41_CMD+8] = 0x02003800 */
    adr     r3, stage1_mips
    subs    r3, #16                  /* r3[16..67] = stage1_mips (52 B) */

.Lstream:
    ldr     r0, .Llit_fifo

    /* Prefill 12 B (r2 = 0..11) with BUSY held; r3[11] == top byte of 0x00013C35 == 0x00! */
    movs    r2, #0
.Lpre:
    ldrb    r1, [r3, r2]
    strb    r1, [r0, #1]
    adds    r2, #1
    cmp     r2, #12
    blo     .Lpre
    strb    r1, [r0]                 /* r1 == 0x00 -> clear BUSY (exact golden 180-B timing!) */

    /* Exact proven 6.00 strb-first FAST17Z loop (18 / 16 / 19 cyc/B) */
.Lloop:
    movs    r1, #0
    cmp     r2, #0x44
    bhs     .Lhi
    ldrb    r1, [r3, r2]
    strb    r1, [r0, #1]
    nop
    nop
    b       .Lend
.Lhi:
    cmp     r2, #0x70
    blo     .Lemit
    adr     r1, .Lframe_ret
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
.Llit_win600:
    .word   0x02003800
.Llit_skip_once:
    .word   0x0200363C
.Lframe_ret:
    .word   0x001FFC90
.Llit_s41_cmd:
    .word   S41_CMD
.Llit_magic:
    .word   MAGIC_INIT
.Llit_stock_s41:
    .word   STOCK_S41
.Llit_fifo:
    .word   FIFO_CTL

/* 52-B IOP stage1 (MIPS R3000 LE): reads 64 blocks (1024 B) to IOP 0x001E0000 & calls RegisterEntry */
.balign 4
stage1_mips:
    .word   0x3C07001E               /* lui   $a3, 0x001E (= 0x001E0000)*/
    .word   0x27BDFF80               /* addiu $sp, $sp, -0x80           */
    .word   0x34040041               /* ori   $a0, $zero, 0x41  <- loop */
    .word   0x0C002A8C               /* jal   0x0000AA30 (ReadConfig)   */
    .word   0x00003021               /* move  $a2, $zero                */
    .word   0x24E70010               /* addiu $a3, $a3, 16              */
    .word   0x30F603FF               /* andi  $s6, $a3, 0x3FF (64 blks) */
    .word   0x1EC0FFFA               /* bgtz  $s6, -6 (to ori $a0,0x41) */
    .word   0x24E4FC00               /* addiu $a0, $a3, -0x400 (0x1E0000)*/
    .word   0x27BD0080               /* addiu $sp, $sp, +0x80           */
    .word   0x0C000733               /* jal   0x00001CCC (RegisterEntry)*/
    .word   0x24053203               /* addiu $a1, $zero, 0x3203        */
    .word   0x08002B6C               /* j     0x0000ADB0 (epilogue)     */

/* ---------------- Thumb LBA-4 PS1/PS2 CD classifier (runs with IRQs enabled!) ---------------- */
/* Reads LBA 4 (6.00 stock @ 0xB414 read LBA 14!) via ROM 0x35324 + 0x3531C,
 * then checks raw+0x24..25 == "ce" (PS1 CD -> r7 = 0, PS2 CD -> r7 = 1) -> 0x0000B51E.
 */
.balign 4
.thumb
.thumb_func
.Lsvc_thumb:
    movs    r0, #4
    str     r0, [sp, #36]            /* LBA = 4 (replaces stock LBA 14!) */
    movs    r0, #1
    str     r0, [sp, #40]            /* count = 1 sector */
    movs    r3, #0
    mvns    r3, r3                   /* r3 = -1 (timeout) */
    movs    r2, #12                  /* len = 12 */
    add     r1, sp, #32              /* msg = sp+32 (header still intact from 0xB404!) */
    movs    r0, #2                   /* queue = 2 */
    ldr     r4, .Llit_sendmsg        /* 0x00035325 (Thumb) */
    bl      .Lbx_r4
    movs    r2, #0
    mvns    r2, r2                   /* r2 = -1 */
    movs    r1, #3                   /* queue = 3 */
    add     r0, sp, #28              /* &reply */
    ldr     r4, .Llit_waitmsg        /* 0x0003531D (Thumb) */
    bl      .Lbx_r4
    movs    r7, #0                   /* default: 0 (PS1 CD / read error) */
    ldr     r0, [sp, #28]
    movs    r3, #4
    ldrsb   r0, [r0, r3]
    cmp     r0, #0
    bne     .Lsvc_ret
    ldr     r1, .Llit_cd_dsp         /* 0x03600000 */
    movs    r0, #2
    strb    r0, [r1, #0]             /* [0x03600000] = 2 (CD buffer read enable) */
    adds    r1, #0x80                /* r1 = 0x03600080 */
    movs    r0, #0
    strb    r0, [r1, #5]             /* [0x03600085] = 0 */
    strb    r0, [r1, #8]             /* [0x03600088] = 0 */
    movs    r0, #0x24
    strb    r0, [r1, #9]             /* [0x03600089] = 0x24 (raw+0x24 = user+0x0C "ce") */
    subs    r1, #0x50                /* r1 = 0x03600030 */
    ldrb    r2, [r1, #4]             /* [0x03600034] = raw+0x25 ('e' = 0x65) */
    ldrb    r0, [r1, #5]             /* [0x03600035] = raw+0x24 ('c' = 0x63) */
    cmp     r0, #0x63
    bne     .Lis_ps2_cd
    cmp     r2, #0x65
    beq     .Lsvc_ret                /* "ce" -> r7 = 0 (PS1 CD!) */
.Lis_ps2_cd:
    movs    r7, #1                   /* != "ce" -> r7 = 1 (PS2 CD!) */
.Lsvc_ret:
    ldr     r3, .Llit_cd_epilogue    /* 0x0000B51F (Thumb) */
    bx      r3
.Lbx_r4:
    bx      r4

.balign 4
.Llit_sendmsg:    .word 0x00035325
.Llit_waitmsg:    .word 0x0003531D
.Llit_cd_dsp:     .word 0x03600000
.Llit_cd_epilogue:.word 0x0000B51F
