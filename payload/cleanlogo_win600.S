/* 768-B IOP + EE Clean All-Region PS2LOGO + Reset BOOT.ELF payload for BIOS 2.00E (MechaCon 6.00).
 *
 * Stored in MechaCon 6.00 free SRAM at 0x02003800..0x02003AFF (loaded via 64-block = 1024-B read
 * into IOP RAM 0x001E0000..0x001E03FF during OSDCNF boot).
 *
 * Layout in IOP RAM (base = 0x001E0000):
 *   +0x000 ( 48 B): IOP _entry -> patches MODLOAD prefix check (0x800149E8),
 *                   then tail-calls sceSifSetDma(0x001E0030, 5)
 *   +0x030 ( 80 B): 5 SIF DMA descriptors (all src/dest/size 16-B aligned):
 *                     [0] +0x080 ( 16 B) -> EE 0x002024C0 (checkDVDKey -> return 0)
 *                     [1] +0x090 ( 16 B) -> EE 0x00202CD0 (0x00202CDC = b 0x00202CEC)
 *                     [2] +0x0A0 ( 16 B) -> EE 0x00202D10 (0x00202D14 = jal 0x00081478)
 *                     [3] +0x0B0 ( 16 B) -> EE 0x00209370 (0x00209378 = j 0x00081580 boot_elf_hook)
 *                     [4] +0x0C0 (576 B) -> EE 0x00081400 (KRAM: patchedExecPS2 + unscrambleLogo
 *                                           + clean_logo_launcher + boot_elf_hook)
 */
    .set noreorder
    .set noat
    .section .text

.equ EE_KRAM_BASE,      0x00081400
.equ STR_EELOADCNF_LO,  0x156C      /* EE 0x0008156C (file +0x22C) */
.equ REGION_INSN_LO,    0x157C      /* EE 0x0008157C (file +0x23C) */
.equ STR_BOOTELF_LO,    0x172C      /* EE 0x0008172C (file +0x3EC) */
.equ SKIP_FLAG_LO,      0x1740      /* EE 0x00081740 (outside DMA, set by FU3.ELF on cold-boot skip) */
.equ PAD_DMA_BUF_LO,    0x1780      /* EE 0x00081780 (64-B aligned 256-B pad DMA buffer) */

/* ---------------- +0x000 (0x001E0000): IOP _entry (48 B) ---------------- */
iop_entry:
    lui   $t0, 0x8001
    lui   $t1, 0x03E0
    ori   $t1, $t1, 0x0008          /* jr $ra */
    sw    $t1, 0x49E8($t0)          /* MODLOAD prefix check -> jr $ra */
    ori   $t1, $zero, 0x1021        /* addu $v0, $zero, $zero ($v0 = 0) */
    sw    $t1, 0x49EC($t0)          /* delay slot: return 0 */
    lui   $a0, 0x001E
    ori   $a0, $a0, 0x0030          /* &dma_table = 0x001E0030 */
    j     0x00016FC8                /* tail-call sceSifSetDma(0x001E0030, 5) */
    addiu $a1, $zero, 5
    .word 0, 0                      /* pad to +0x030 */

/* ---------------- +0x030 (0x001E0030): 5 SIF DMA descriptors (80 B) ---------------- */
dma_table:
    .word 0x001E0080, 0x002024C0,  16, 0   /* [0] checkDVDKey bypass */
    .word 0x001E0090, 0x00202CD0,  16, 0   /* [1] title-ID bypass -> PS2LOGO */
    .word 0x001E00A0, 0x00202D10,  16, 0   /* [2] LoadExecPS2("rom0:PS2LOGO") hook */
    .word 0x001E00B0, 0x00209370,  16, 0   /* [3] OSDSYS MC0 hook -> boot_elf_hook */
    .word 0x001E00C0, 0x00081400, 832, 0   /* [4] EE KRAM payload (0x00081400..0x0008173F) */

/* ---------------- +0x080: EE 0x002024C0 (16 B) ---------------- */
patch_2024c0:
    .word 0x03E00008                /* 0x002024C0: jr $ra */
    .word 0x0000102D                /* 0x002024C4: move $v0, $zero */
    .word 0x00000000
    .word 0x00000000

/* ---------------- +0x090: EE 0x00202CD0 (16 B) ---------------- */
patch_202cd0:
    .word 0x0220202D                /* 0x00202CD0: move $a0, $s1 (orig) */
    .word 0x0C080A8E                /* 0x00202CD4: jal 0x00202A38 (orig) */
    .word 0x0200282D                /* 0x00202CD8: move $a1, $s0 (orig) */
    .word 0x10000003                /* 0x00202CDC: b 0x00202CEC (PATCHED!) */

/* ---------------- +0x0A0: EE 0x00202D10 (16 B) ---------------- */
patch_202d10:
    .word 0x24050001                /* 0x00202D10: li $a1, 1 (orig) */
    .word 0x0C02051E                /* 0x00202D14: jal 0x00081478 (clean_logo_launcher) */
    .word 0x03A0302D                /* 0x00202D18: move $a2, $sp (orig) */
    .word 0x0000102D                /* 0x00202D1C: move $v0, $zero (orig) */

/* ---------------- +0x0B0: EE 0x00209370 (16 B) ---------------- */
patch_209370:
    .word 0x00000000
    .word 0x00000000
    .word 0x08020560                /* 0x00209378: j 0x00081580 (boot_elf_hook) */
    .word 0x00000000                /* 0x0020937C: nop */

/* ---------------- +0x0C0 -> EE 0x00081400: patchedExecPS2 (68 B) ---------------- */
ee_kram_base:
patchedExecPS2:                     /* EE 0x00081400 */
    lui   $t0, 0x0010               /* $t0 = 0x00100000 */
    sw    $zero, 0x1578($t0)        /* 0x00101578 = nop (disable sceCdDecSet(1,1,5)) */
    lui   $t1, 0x0C02               /* jal 0x00081444 (unscrambleLogo) */
    ori   $t1, $t1, 0x0511          /* (0x00081444 >> 2) & 0xFFFF */
    sw    $t1, 0x1608($t0)          /* 0x00101608 = jal unscrambleLogo */
    lui   $t1, 0x2402               /* 0x24020000 (li $v0, 0) */
    sw    $t1, 0x2118($t0)          /* 0x00102118 = li $v0, 0 (bypass logo checksum) */
    lui   $t2, 0x0008
    lw    $t1, REGION_INSN_LO($t2)  /* 0x24020002 (PAL) or 0x24020000 (NTSC) */
    sw    $t1, 0x2020($t0)          /* 0x00102020 = li $v0, 2|0 (getRegionLoc+8, BEFORE PS2LOGO runs!) */
    addiu $v1, $zero, 0x64          /* syscall FlushCache */
    move  $a0, $zero                /* 0 = WRITEBACK_DCACHE */
    syscall
    addiu $a0, $zero, 2             /* 2 = INVALIDATE_ICACHE */
    syscall
    j     0x010002F0                /* tail-call ExecPS2(0x00100000, a1, a2, a3) */
    lui   $a0, 0x0010               /* [delay slot] restore $a0 = 0x00100000 */

/* ---------------- +0x104 -> EE 0x00081444: unscrambleLogo (52 B) ---------------- */
unscrambleLogo:                     /* EE 0x00081444 */
    move  $t0, $s1                  /* ptr = logo ($s1) */
    addiu $t1, $s1, 0x6000          /* end = logo + 0x6000 */
    lbu   $t2, 0($s1)               /* key = logo[0] */
.Lunsc:
    lbu   $t3, 0($t0)
    xor   $t3, $t3, $t2
    sll   $v0, $t3, 3
    srl   $t3, $t3, 5
    or    $t3, $v0, $t3
    addiu $t0, $t0, 1
    bne   $t0, $t1, .Lunsc
    sb    $t3, -1($t0)
    jr    $ra
    move  $v0, $zero

/* ---------------- +0x138 -> EE 0x00081478: clean_logo_launcher ---------------- */
clean_logo_launcher:                /* EE 0x00081478 */
    addiu $sp, $sp, -0x40

    /* 0. Detect VMODE (PAL vs NTSC) from OSDSYS's already-loaded SYSTEM.CNF @ 0x002C9280 */
    lui   $t0, 0x002D
    addiu $t0, $t0, -28032          /* $t0 = 0x002C9280 (SYSTEM.CNF) */
    lui   $t1, 0x2402               /* default: 0x24020000 = li $v0, 0 (NTSC) */
.Lfind_vmode:
    lbu   $t2, 0($t0)
    beq   $t2, $zero, .Ldone_vmode
    addiu $t0, $t0, 1
    addiu $t3, $t2, -0x56           /* 'V' */
    bne   $t3, $zero, .Lfind_vmode
    lbu   $t2, 0($t0)
    addiu $t3, $t2, -0x4D           /* 'M' */
    bne   $t3, $zero, .Lfind_vmode
    nop
.Lfind_pal:
    lbu   $t2, 0($t0)
    beq   $t2, $zero, .Ldone_vmode
    addiu $t0, $t0, 1
    addiu $t3, $t2, -0x50           /* 'P' */
    bne   $t3, $zero, .Lfind_pal
    lbu   $t2, 0($t0)
    addiu $t3, $t2, -0x41           /* 'A' */
    bne   $t3, $zero, .Lfind_pal
    lbu   $t2, 1($t0)
    addiu $t3, $t2, -0x4C           /* 'L' */
    bne   $t3, $zero, .Lfind_pal
    nop
    ori   $t1, $t1, 2               /* 0x24020002 = li $v0, 2 (PAL) */
.Ldone_vmode:
    lui   $t0, 0x0008
    sw    $t1, REGION_INSN_LO($t0)

    /* 1. Re-enable SIF RPC */
    jal   0x002706F0                /* sceSifExitRpc() */
    nop
    jal   0x00270718                /* sceSifInitRpc(0) */
    move  $a0, $zero

    /* 2. Load packed rom0:PS2LOGO to 0x01000000 */
    lui   $a0, 0x002B
    addiu $a0, $a0, -3496           /* 0x002AF258 = "rom0:PS2LOGO" */
    jal   0x00256E98                /* SifLoadElf("rom0:PS2LOGO", &elf) */
    addiu $a1, $sp, 0x10

    /* 3. Hook PS2LOGO 2.00E unpacker ExecPS2 @ 0x0100011C -> jal 0x00081400 */
    lui   $t0, 0x0100
    lui   $t1, 0x0C02
    ori   $t1, $t1, 0x0500
    sw    $t1, 0x011C($t0)

    /* 4. Reboot IOP with "rom0:UDNL rom0:EELOADCNF" */
    lui   $a0, 0x0008
    jal   0x0026F628                /* sceSifRebootIop("rom0:EELOADCNF") */
    ori   $a0, $a0, STR_EELOADCNF_LO
.Lsync_iop:
    jal   0x0026F720                /* sceSifSyncIop() */
    nop
    beq   $v0, $zero, .Lsync_iop
    nop

    /* 5. FlushCache(0) + FlushCache(2) */
    addiu $v1, $zero, 0x64
    move  $a0, $zero
    syscall
    addiu $a0, $zero, 2
    syscall

    /* 6. ExecPS2(elf.epc, elf.gp, 2, {"rom0:PS2LOGO", s0}) */
    lui   $t0, 0x002B
    addiu $t0, $t0, -3496
    sw    $t0, 0x20($sp)
    sw    $s0, 0x24($sp)
    lw    $a0, 0x10($sp)
    lw    $a1, 0x14($sp)
    addiu $a2, $zero, 2
    j     0x002584F0                /* ExecPS2 */
    addiu $a3, $sp, 0x20

    .org 0x22C                      /* EE 0x0008156C */
str_eeloadcnf:
    .asciz "rom0:EELOADCNF"

    .org 0x23C                      /* EE 0x0008157C */
region_insn:
    .word 0x24020000

/* ---------------- +0x240 -> EE 0x00081580: boot_elf_hook ---------------- */
/* Called from OSDSYS 2.00E 0x00209378 on every Reset when MC is present.
 * 1. If FU3.ELF set KRAM_SKIP_BOOT_FLAG ("SKIP"), clear it and return to stock OSDSYS.
 * 2. Loads mc0:BOOT/BOOT.ELF; if missing -> returns immediately (0 ms pad delay!).
 * 3. If present -> checks Port 0 controller for Cross/Circle/Triangle/Square (rdata[3] & 0xF0 != 0xF0):
 *    - Held -> closes pad cleanly and returns to stock OSDSYS + Clean PS2LOGO!
 *    - Not held -> clean IOP reset + ExecPS2(mc0:BOOT/BOOT.ELF)!
 */
    .org 0x240                      /* EE 0x00081580 */
boot_elf_hook:
    addiu $sp, $sp, -0x200
    sd    $ra, 0x1F0($sp)
    sd    $s0, 0x1E0($sp)
    sd    $s1, 0x1D0($sp)

    /* 1. One-shot skip flag from FU3.ELF cold-boot button hold */
    lui   $t0, 0x0008
    lw    $t1, SKIP_FLAG_LO($t0)
    lui   $t2, 0x534B
    ori   $t2, $t2, 0x4950          /* "SKIP" */
    bne   $t1, $t2, .Ltry_load
    nop
    sw    $zero, SKIP_FLAG_LO($t0)  /* consume one-shot flag */
    b     .Lno_bootelf
    nop

.Ltry_load:
    lui   $a0, 0x0008
    ori   $a0, $a0, STR_BOOTELF_LO  /* "mc0:BOOT/BOOT.ELF" */
    jal   0x00256E98                /* SifLoadElf("mc0:BOOT/BOOT.ELF", &elf) */
    addiu $a1, $sp, 0x10
    bltz  $v0, .Lno_bootelf
    lw    $t0, 0x10($sp)            /* elf.epc */
    blez  $t0, .Lno_bootelf
    nop

    /* 2. BOOT.ELF exists! Start GS VSync (SetGsCrt(1,3,1) syscall 2) so XPADMAN polls Port 0! */
    addiu $v1, $zero, 2
    addiu $a0, $zero, 1
    addiu $a1, $zero, 3
    addiu $a2, $zero, 1
    syscall

    jal   0x00257140                /* scePadInit(0) */
    move  $a0, $zero
    move  $a0, $zero                /* port 0 */
    move  $a1, $zero                /* slot 0 */
    lui   $a2, 0x0008
    jal   0x00257420                /* scePadPortOpen(0, 0, 0x00081780) */
    ori   $a2, $a2, PAD_DMA_BUF_LO

    mfc0  $s0, $9                   /* start ticks */
    move  $s1, $zero                /* held = 0 */
.Lpad_wait:
    mfc0  $t3, $9
.Lpad_dly:
    mfc0  $t1, $9
    subu  $t1, $t1, $t3
    lui   $t2, 0x005A               /* ~20 ms @ 294.912 MHz */
    sltu  $t2, $t1, $t2
    bne   $t2, $zero, .Lpad_dly
    move  $a0, $zero
    jal   0x00257868                /* scePadGetState(0, 0) */
    move  $a1, $zero
    addiu $t0, $v0, -6              /* PAD_STATE_STABLE (6)? */
    beq   $t0, $zero, .Lpad_read
    addiu $t0, $v0, -2              /* PAD_STATE_FINDCTP1 (2)? */
    beq   $t0, $zero, .Lpad_read
    mfc0  $t1, $9
    subu  $t1, $t1, $s0
    lui   $t2, 0x2600               /* ~637M ticks (~2160 ms @ 294.912 MHz) */
    sltu  $t2, $t1, $t2
    bne   $t2, $zero, .Lpad_wait
    nop
    b     .Lpad_close
    move  $a0, $zero

.Lpad_read:
    mfc0  $s0, $9
.Lpad_settle:
    mfc0  $t1, $9
    subu  $t1, $t1, $s0
    lui   $t2, 0x00E0               /* ~50 ms @ 294.912 MHz */
    sltu  $t2, $t1, $t2
    bne   $t2, $zero, .Lpad_settle
    move  $a0, $zero
    move  $a1, $zero
    jal   0x002577E8                /* scePadRead(0, 0, sp+0x40) */
    addiu $a2, $sp, 0x40
    beq   $v0, $zero, .Lpad_close
    lbu   $t0, 0x43($sp)            /* rdata[3]: bits 4..7 = Triangle/Circle/Cross/Square (active-low) */
    andi  $t0, $t0, 0xF0
    addiu $t0, $t0, -0xF0
    beq   $t0, $zero, .Lpad_close
    move  $a0, $zero
    addiu $s1, $zero, 1

.Lpad_close:
    jal   0x002575C8                /* scePadPortClose(0, 0) */
    move  $a1, $zero
    jal   0x00257280                /* scePadEnd() */
    nop
    bne   $s1, $zero, .Lno_bootelf  /* Face button held -> skip BOOT.ELF! */
    nop

    /* 3. Launch mc0:BOOT/BOOT.ELF: clean IOP reset ("") + FlushCache(0/2) + ExecPS2 */
    lui   $a0, 0x002B
    jal   0x0026F628                /* sceSifRebootIop("") */
    addiu $a0, $a0, -3400
.Lsync_boot:
    jal   0x0026F720                /* sceSifSyncIop() */
    nop
    beq   $v0, $zero, .Lsync_boot
    nop
    addiu $v1, $zero, 0x64
    move  $a0, $zero
    syscall
    addiu $a0, $zero, 2
    syscall
    lui   $t0, 0x0008
    ori   $t0, $t0, STR_BOOTELF_LO
    sw    $t0, 0x20($sp)            /* argv[0] = "mc0:BOOT/BOOT.ELF" */
    lw    $a0, 0x10($sp)            /* elf.epc */
    lw    $a1, 0x14($sp)            /* elf.gp */
    addiu $a2, $zero, 1             /* argc = 1 */
    j     0x002584F0                /* ExecPS2 */
    addiu $a3, $sp, 0x20            /* argv */

.Lno_bootelf:
    ld    $s1, 0x1D0($sp)
    ld    $s0, 0x1E0($sp)
    ld    $ra, 0x1F0($sp)
    jr    $ra
    addiu $sp, $sp, 0x200

    .org 0x3EC                      /* EE 0x0008172C */
str_bootelf:
    .asciz "mc0:BOOT/BOOT.ELF"

    .org 0x400                      /* Total image = 1024 bytes (0x400 = 64 blocks exact!) */
