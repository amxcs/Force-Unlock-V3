# Force Unlock V3 — MechaCon 5.00–5.12 & 6.00–6.12 Patch Map

The installer embeds payloads for all twelve retail Dragon MechaCon revisions (`5.00`–`5.12` and `6.00`–`6.12`), unified on the **16-byte Variant B (`LBA 10` TMD `0xFF`) CD classifier**:
- **MechaCon 5.00** (`05.00`/`05.01` / `2003-01-20 15:28`) + **BIOS 1.70 / 1.90** (`SCPH-50000`) — `src/blobs_500.h`, `payload/body500.S` (`152 / 184 B`)
- **MechaCon 5.02** (`05.02`/`05.03` / `2003-03-05 22:40`) + **BIOS 1.70 / 1.90** (`SCPH-5000x`) — `src/blobs_502.h`, `payload/body502.S` (`152 / 184 B`)
- **MechaCon 5.04** (`05.04`/`05.05` / `2003-04-08 23:27`) + **BIOS 1.70 / 1.90** (`SCPH-5000x`) — `src/blobs_504.h`, `payload/body504.S` (`152 / 184 B`)
- **MechaCon 5.06** (`05.06`/`05.07` / `2003-06-25 23:03`) + **BIOS 1.90** (`SCPH-5000x`) — `src/blobs_506.h`, `payload/body506.S` (`152 / 184 B`)
- **MechaCon 5.06MX** (`05.06`/`05.07` / `2004-04-06 13:05`) + **BIOS 1.90** (`SCPH-5000x`) — `src/blobs_506mx.h`, `payload/body506mx.S` (`152 / 184 B`)
- **MechaCon 5.12** (`05.0c`/`05.0d` / `2003-11-20 20:05`) + **BIOS 1.90** (`SCPH-5000x`) — `src/blobs_512.h`, `payload/body512.S` (`152 / 184 B`)
- **MechaCon 6.00** (`06.00`/`06.01` / `2004-06-21 09:53`) + **BIOS 2.00E** (`SCPH-7000x`) — `src/blobs_600.h`, `payload/body600.S` (`152 / 184 B`)
- **MechaCon 6.02** (`06.02`/`06.03` / `2004-07-20 09:04`) + **BIOS 2.00E** (`SCPH-7000x`) — `src/blobs_602.h`, `payload/body602.S` (`180 / 184 B`)
- **MechaCon 6.04** (`06.04`/`06.05` / `2004-12-10 01:30`) + **BIOS 2.00E** (`SCPH-7000x`) — `src/blobs_604.h`, `payload/body604.S` (`152 / 184 B`)
- **MechaCon 6.06** (`06.06` / `2005-04-27 09:17`) + **BIOS 2.20** (`SCPH-7500x`) — `src/blobs_606.h`, `payload/body606.S` (`144 / 184 B`)
- **MechaCon 6.10** (`06.0b` / `2006-03-29 06:48`) + **BIOS 2.20** (`SCPH-7700x`) — `src/install_blobs.h`, `payload/body610.S` (`144 / 184 B`)
- **MechaCon 6.12** (`06.0c` / `2007-01-29 03:47`) + **BIOS 2.20** (`SCPH-7900x`) / **BIOS 2.20 & 2.30** (`SCPH-9000x`) — `src/blobs_612.h`, `payload/body612.S` (`144 / 184 B`)

All `OSDCNF` IOP modules and `OSDSYS` patch targets (`0x002024D0`, `0x00202D60`) are identical across these BIOS revisions, so `install_window[128]`, `install_window_skiplogo[128]`, and `install_latch328[32]` are shared. `MechaCon 6.06` uses the exact same RAM addresses as `6.10` (only `STOCK_S41 = 0x000143D1` and the 4 ROM slot addresses differ). On `MechaCon 6.12`, MechaCon RAM addresses are shifted by `+0xD4` relative to `6.10` (`BODY_BASE = 0x02002F48`, `S41_CMD = 0x02001D48`, `WINDOW = 0x02001744`, `LATCH328 = 0x02001724`, `ReadKey = 0x020019BC`).

---

## 1. Hardware ROM Patch Slots (Header of `install_container[224]`, NVM words `400..511`)

MechaCon decrypts the 224-byte DES-ECB container on boot, loads the 4 hardware ROM patch slots below, and places the 184-byte body in RAM (`0x02002E74` on `6.06`/`6.10`, `0x02002F48` on `6.12`).

### MechaCon 5.00 (`SCPH-50000`, BIOS 1.70 / 1.90)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00033B60` | `0x02002C65` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body500.S` (Thumb, `prefill=12`, `18/16/19 cyc/B`, `152 / 184 B`; stock `S41 = 0x000134E1`). |
| **1** | `0x00004D70` | `0x46C0E7DB` | `b #0x4D2A; nop` | DVD vs. DVD-Video unlock (0 B in `body500.S`): `r0 == 0/1` take stock paths `0x4D7A`/`0x4D8E`; non-DVD-Video branches to `0x4D2A`. |
| **2** | `0x0000B514` | `0x200A70D8` | `strb r0, [r3, #3]; movs r0, #10` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000B5A8` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): reads `LBA 10 raw+0x99` into `r0` → `svc #0` @ `0xB5AA` → 16-B `svc_stub` (`ldr r0, [sp], #52; cmp r0, #0xFF; movne r7, #1; adds pc, lr, #0x54` → `0x0000B600`). |

On `MechaCon 5.00`, `BODY_BASE = 0x02002C50`, `S41_CMD = 0x02001BA4`, `WINDOW = 0x0200161C`, `LATCH328 = 0x020015FC`, `ReadKey = 0x02001824` (`+0x10 = 0x02001834`), `EJECT_WORD = 0x02000228`, and it auto-selects `install_window_170[128]` (BIOS `1.70`) or `install_window_600[128]` (BIOS `1.90`) via `rom0:ROMVER`.

### MechaCon 5.02 (`SCPH-5000x`, BIOS 1.70 / 1.90)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x000340B8` | `0x02002C71` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body502.S` (Thumb, `prefill=12`, `18/16/19 cyc/B`, `152 / 184 B`; stock `S41 = 0x000139B9`). |
| **1** | `0x00004F10` | `0xE7DBD00E` | `beq #0x4F30; b #0x4ECC` | DVD vs. DVD-Video unlock (0 B in `body502.S`). |
| **2** | `0x0000B860` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000B8EC` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xB8EE` → 16-B `svc_stub` (`cmp r0, #0xFF; movne r7, #1; adds pc, lr, #0x7A` → `0x0000B96A`). |

On `MechaCon 5.02`, `BODY_BASE = 0x02002C5C`, `S41_CMD = 0x02001BB0`, `WINDOW = 0x0200161C`, `LATCH328 = 0x020015FC`, `ReadKey = 0x02001824` (`+0x10 = 0x02001834`), `EJECT_WORD = 0x02000228`, and it auto-selects `install_window_170[128]` (BIOS `1.70`) or `install_window_600[128]` (BIOS `1.90`) via `rom0:ROMVER`.

### MechaCon 5.04 (`SCPH-5000x`, BIOS 1.70 / 1.90)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x000342B8` | `0x02002C75` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body504.S` (Thumb, `prefill=12`, `18/16/19 cyc/B`, `152 / 184 B`; stock `S41 = 0x00013B21`). |
| **1** | `0x00004F24` | `0xE7DBD00E` | `beq #0x4F44; b #0x4EE0` | DVD vs. DVD-Video unlock (0 B in `body504.S`). |
| **2** | `0x0000B874` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000B900` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xB902` → 16-B `svc_stub` → `adds pc, lr, #0x7A` → `0x0000B97E`. |

`MechaCon 5.04` uses the exact same RAM addresses and DVD/CD ROM slots as `5.06` (only `S41_SLOT = 0x000342B8` differs). The installer reads `rom0:ROMVER` at runtime to automatically select `install_window_170[128]` (`OSDSYS 1.70E/A/J`: `0x002024C0` + `0x00202A60`) on BIOS `1.70` consoles or `install_window_600[128]` (`0x002024C0` + `0x00202CD0`) on BIOS `1.90` consoles.

### MechaCon 5.06 (`SCPH-5000x`, BIOS 1.90)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x000342C0` | `0x02002C75` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body506.S` (Thumb, `prefill=12`, `18/16/19 cyc/B`, `152 / 184 B`; stock `S41 = 0x00013B21`). |
| **1** | `0x00004F24` | `0xE7DBD00E` | `beq #0x4F44; b #0x4EE0` | DVD vs. DVD-Video unlock (0 B in `body506.S`): `r0 == 0/1` (DVD-Video / FreeDVDBoot) still take stock paths `0x4F30`/`0x4F44`; non-DVD-Video branches to `0x4EE0` (PS2 DVD + ReadKey latch). |
| **2** | `0x0000B874` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` (`0xFF` TMD byte on PS1, key `<= 0xFD` on PS2 CD) instead of `LBA 14`. |
| **3** | `0x0000B900` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xB902` → `table[0]` (`0x02002C60`) → 16-B `svc_stub` (`0x02002C64`, `cmp r0, #0xFF; movne r7, #1; adds pc, lr, #0x7A` → `0x0000B97E`). |

On `MechaCon 5.06`, `BODY_BASE = 0x02002C60`, `S41_CMD = 0x02001BB4`, `WINDOW = 0x02001620`, `LATCH328 = 0x02001600`, `ReadKey = 0x02001828` (`+0x10 = 0x02001838`), `EJECT_WORD = 0x02000228` (bit 6 = debounced Eject button), and it shares `install_window_600[128]` (BIOS `1.90`).

### MechaCon 5.06MX (`SCPH-5000x`, BIOS 1.90)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x0003430C` | `0x02002C75` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body506mx.S` (Thumb, `prefill=12`, `18/16/19 cyc/B`, `152 / 184 B`; stock `S41 = 0x00013B35`). |
| **1** | `0x00004E40` | `0xE7DBD00F` | `beq #0x4E62; b #0x4DFC` | DVD vs. DVD-Video unlock (0 B in `body506mx.S`): `r0 == 0/1` (DVD-Video / FreeDVDBoot) still take stock paths `0x4E4E`/`0x4E62`; non-DVD-Video branches to `0x4DFC` (PS2 DVD + ReadKey latch). |
| **2** | `0x0000B848` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000B8D4` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xB8D6` → `table[0]` (`0x02002C60`) → 16-B `svc_stub` (`0x02002C64`, `cmp r0, #0xFF; movne r7, #1; adds pc, lr, #0x7A` → `0x0000B952`). |

`MechaCon 5.06MX` uses the exact same RAM addresses as `5.06` (`BODY_BASE = 0x02002C60`, `S41_CMD = 0x02001BB4`, `WINDOW = 0x02001620`, `LATCH328 = 0x02001600`, `ReadKey = 0x02001828`, `EJECT_WORD = 0x02000228`) and shares `install_window_600[128]` (BIOS `1.90`).

### MechaCon 5.12 (`SCPH-5000x`, BIOS 1.90)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00035EB0` | `0x02002CA5` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body512.S` (Thumb, `prefill=12`, `18/16/19 cyc/B`, `152 / 184 B`; stock `S41 = 0x00014091`). |
| **1** | `0x00004F30` | `0xE7DBD00E` | `beq #0x4F50; b #0x4EEC` | DVD vs. DVD-Video unlock (0 B in `body512.S`): `r0 == 0/1` (DVD-Video / FreeDVDBoot) still take stock paths `0x4F3C`/`0x4F50`; non-DVD-Video branches to `0x4EEC` (PS2 DVD + ReadKey latch). |
| **2** | `0x0000B890` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000B91C` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xB91E` → `table[0]` (`0x02002C90`) → 16-B `svc_stub` (`0x02002C94`, `cmp r0, #0xFF; movne r7, #1; adds pc, lr, #0x7A` → `0x0000B99A`). |

On `MechaCon 5.12`, `BODY_BASE = 0x02002C90`, `S41_CMD = 0x02001BE4`, `WINDOW = 0x0200164C`, `LATCH328 = 0x0200162C`, `ReadKey = 0x02001858` (`+0x10 = 0x02001868`), and `EJECT_WORD = 0x02000228` (bit 6 = debounced Eject button: `1` = released, `0` = held for Fat hardware recovery guard). BIOS `1.90` (`0190E/A/C/H/R`) has byte-identical `IOPBTCONF`, `EECONF`, `LOADCORE`, `SIFINIT`, and `SIFMAN` to `2.00E`, and identical `OSDSYS` patch targets (`0x002024C0` and `0x00202CD0`), so it shares `install_window_600[128]`.

### MechaCon 6.00 (`SCPH-7000x`, BIOS 2.00E)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00035DA8` | `0x02002E61` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body600.S` (Thumb, `prefill=12`, `152 / 184 B` merged loop). |
| **1** | `0x00004E80` | `0xE7DBD00F` | `beq #0x4EA2; b #0x4E3C` | DVD vs. DVD-Video unlock: non-DVD-Video branches to `0x4E3C` (sets `0x020000FB` bit 1 for the N-cmd `0x0C` ReadKey latch path). |
| **2** | `0x0000B414` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000B4A0` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xB4A2` → `table[0]` (`0x02002E4C`) → 16-B `svc_stub` (`0x02002E50`, `cmp r0, #0xFF; movne r7, #1; adds pc, lr, #0x7A` → `0x0000B51E`). |

On `MechaCon 6.00`, `BODY_BASE = 0x02002E4C`, `S41_CMD = 0x02001C1C`, `WINDOW = 0x0200165C`, `LATCH328 = 0x0200163C`, `ReadKey = 0x02001890` (`+0x10 = 0x020018A0`), and `install_window_600[128]` targets `OSDSYS 2.00E` (`0x002024C0` `checkDVDKey` and `0x00202CD0` direct `LoadExecPS2(BOOT2, 0, NULL)`).

### MechaCon 6.02 (`SCPH-7000x`, BIOS 2.00E)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x000362F8` | `0x02002E85` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body602.S` (Thumb, `prefill=12`, `180 / 184 B` merged loop). |
| **1** | `0x00004B98` | `0x2700DF01` | `svc #1; movs r7, #0` | DVD / Open-Lid DVD-Video: `svc_dvd` (`0x02002E6C`, 24 B) checks ReadKey latch `[0x020018A8]`: closed-lid boot (`!= 0`) returns to `0x4B9A` → PS2 DVD (`0x14`); open-lid COLD boot (`== 0`) returns to `0x4BD8` (`bl 0xAA3C`, UDF/`VIDEO_TS`) → DVD-Video (`0xFE`/`0xFC`). |
| **2** | `0x0000B570` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000B604` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xB606` → `table[0]` (`0x02002E54`) → 16-B `svc_stub` (`0x02002E5C`, `cmp r0, #0xFF; movne r7, #0; adds pc, lr, #0x86` → `0x0000B68E`). |

On `MechaCon 6.02`, `BODY_BASE = 0x02002E54`, `S41_CMD = 0x02001C24`, `WINDOW = 0x02001658`, `LATCH328 = 0x02001638`, `ReadKey = 0x02001898` (`+0x10 = 0x020018A8`), and it shares `install_window_600[128]` (`OSDSYS 2.00E`).

### MechaCon 6.04 (`SCPH-7000x`, BIOS 2.00E)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00036DF8` | `0x02002E85` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body604.S` (Thumb, `prefill=12`, `18/16/19 cyc/B`, `152 / 184 B`). |
| **1** | `0x00004EBC` | `0xE7A8BC01` | `pop {r0}; b #0x4E12` | DVD vs. DVD-Video unlock (0 B in `body604.S`): `r0 == 0/1` (DVD-Video / FreeDVDBoot) still take stock paths `0x4EC4`/`0x4ED8`; non-DVD-Video branches to `0x4E12`. |
| **2** | `0x0000B868` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000B8FC` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xB8FE` → 16-B `svc_stub` (`0x02002E74`, `adds pc, lr, #0x86` → `0x0000B986`). |

On `MechaCon 6.04`, `BODY_BASE = 0x02002E70`, `S41_CMD = 0x02001C70`, `WINDOW = 0x0200166C`, `LATCH328 = 0x0200164C`, `ReadKey = 0x020018E4` (`+0x10 = 0x020018F4`), `LID_WORD = 0x02000224`, and it shares `install_window_600[128]` (`OSDSYS 2.00E`).

### MechaCon 6.06 (`SCPH-7500x`)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00037190` | `0x02002E89` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body606.S` (Thumb, `144 / 184 B`). |
| **1** | `0x00004ED0` | `0xE7A8BC01` | `pop {r0}; b #0x4E26` | DVD vs. DVD-Video unlock (0 B in `body606.S`): `r0 == 0/1` still take stock paths; non-DVD-Video branches to `0x4E26`. |
| **2** | `0x0000B9AC` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000BA40` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xBA42` → 16-B `svc_stub` (`0x02002E78`, `adds pc, lr, #0x86` → `0x0000BACA`). |

### MechaCon 6.10 (`SCPH-7700x`)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00037204` | `0x02002E89` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body610.S` (Thumb, `144 / 184 B`). |
| **1** | `0x00004EF4` | `0xE7A8BC01` | `pop {r0}; b #0x4E4A` | DVD vs. DVD-Video unlock (0 B in `body610.S`): `r0 == 0/1` (DVD-Video / FreeDVDBoot) still take stock paths `0x4EFC`/`0x4F10`; non-DVD-Video branches to `0x4E4A`. |
| **2** | `0x0000BA10` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000BAA4` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xBAA6` → 16-B `svc_stub` (`0x02002E78`, `adds pc, lr, #0x86` → `0x0000BB2E`). |

### MechaCon 6.12 (`SCPH-7900x` / `SCPH-9000x`)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00038028` | `0x02002F5D` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body612.S` (Thumb, `144 / 184 B`). |
| **1** | `0x00004ECC` | `0xE7A8BC01` | `pop {r0}; b #0x4E22` | DVD vs. DVD-Video unlock (0 B in `body612.S`): `r0 == 0/1` still take stock paths; non-DVD-Video branches to `0x4E22`. |
| **2** | `0x0000B9A0` | `0x9009200A` | `movs r0, #10; str r0, [sp, #0x24]` | CD classifier: reads `LBA 10` instead of `LBA 14`. |
| **3** | `0x0000BA34` | `0xDF007900` | `ldrb r0, [r0, #4]; svc #0` | CD classifier (Variant B): `svc #0` @ `0xBA36` → 16-B `svc_stub` (`0x02002F4C`, `adds pc, lr, #0x86` → `0x0000BABE`). |

---

## 2. Container Body (`payload/body610.S`, `144 / 184 B` Variant B at `0x02002E74`)

| Offset | RAM Address | Size | Component |
|---|---|---:|---|
| `+0x00` | `0x02002E74` | `4 B` | `table[0]` pointer to `svc_stub` (`0x02002E78`) for ROM SVC dispatcher (`0x000369B4`). |
| `+0x04` | `0x02002E78` | `16 B` | `svc_stub` (ARM, 4 insns, 8 cyc): `ldr r0, [sp], #52` pops caller `r0` (`LBA 10 raw+0x99` read by stock `ldrb r0, [r0, #4]`) and reclaims `sp_svc`; `cmp r0, #0xFF` (`0xFF` on 100% of PS1 TMD models vs. key `<= 0xFD` or `0x00` on PS2 CD), `movne r7, #0`, fused atomic Thumb return `adds pc, lr, #0x86` → `0x0000BB2E`. |
| `+0x14` | `0x02002E88` | `124 B` | `sender_entry` (Thumb, `104 B` code + `20 B` pool): `S41_CMD` filter (`0x02000101`), derived `LID_WORD` (`MAGIC_INIT + 0xFF + 0x24`), Task 3 `r4` Reset detection, stock `S41` setup (`offset=0x20, blocks=8`), 116-byte stream to IOP `stage1` (`movs r2, #0` counter `0..115`, `subs r1, #0x80` `BUSY` clear, `PACE=2`), and 32-byte ReadKey RAM latch copy. |

---

## 3. ReadKey RAM Latch (`install_latch328[32]`, NVM words `328..343`)

- Loaded by MechaCon boot (`0x45A6`) into RAM `0x02001650..0x0200166F` (both 16-byte blocks pass mode-0 checksum `0x00`).
- Copied by `sender_entry` into `0x020018F8..0x02001917` (ReadKey table entries 1 & 2, key prefix `B3 69 91 39 ED`), persisting across IOP resets.

---

## 4. IOP / EE Window `B2..B9` (`install_window[128]`, NVM words `360..399` + `256..279`)

- All 8 × 16-byte blocks pass MechaCon mode-0 checksum (`byte[15] == sum(byte[0..14]) & 0xFF`).
- Active OSD/RGB words (`344..359`), DVD-Player settings (`280..327`), and factory calibration (`0..255`) are untouched.

| Block | Offset | Contents |
|---|---|---|
| `B2` | `+0x00` | `xfer[0]`: SIF DMA descriptor (`0x001E0078` → EE `0x002024D0`, 16 B, `OSDSYS checkDVDKey`). |
| `B3` | `+0x10` | `xfer[1]`: SIF DMA descriptor (`0x001E0068` → EE `0x00202D60`, 16 B, `OSDSYS title-ID bypass`). |
| `B4` | `+0x20` | `_entry` (`lui $a0, 0xA01E; j 0x00016FC8; addi $a1, $zero, 2` → `sceSifSetDma`) + `4 B` free. |
| `B5` | `+0x30` | `4 B` free + `stage1[0..2]` (starts at exact RAM `0x020016C4`). |
| `B6..B7` | `+0x40..+0x5F` | `stage1[3..10]`: reads `8 × 16 B` (`B2..B9`) via `SCMD 0x41` into IOP `0x001E0000` and registers `_entry`. |
| `B8` | `+0x60` | `stage1[11..12]` + `blk1[0..1]` (`0x00202D60` patch: stock-logo `jal 0x202a48; move $a1, $s0` or Skip-Logo `move $a0, $s0; andi $a1, $zero, 0xdf`). |
| `B9` | `+0x70` | `blk1[2..3]` (stock-logo `b 0x202D80; nop` or Skip-Logo `li $v1, 6; syscall` for direct `LoadExecPS2`) + `blk0` (`jr $ra; andi $v0, $zero, imm` for `0x002024D0`). |

---

## 5. Clean PS2LOGO (`OFF Clean (Exp)`, MechaCon `6.06` / `6.10` / `6.12`, `448 B` NVM)

Experimental IOP-side `PS2LOGO` unscrambler for BIOS `2.20` / `2.30` (`src/blobs_cleanlogo.h`, `payload/body606_cleanlogo.S`, `payload/body610_cleanlogo.S`, `payload/body612_cleanlogo.S`, `184 / 184 B` body). Uses `+64 B` over the stock `384 B` layout (`448 B` total in MechaCon NVM) with no memory card or EE KRAM hook required.

### Dual-Trigger `r4` State Machine (`sender_entry`, `164 B`)

| `r4` | Trigger | Action |
|---|---|---|
| `0 → 1` | `OSDCNF` 1st `S41` | Refused (stock `S41`). |
| `1 → 2` | `OSDCNF` 2nd `S41` | **Fires `OSDCNF`** (`frame_ret = 0x001FFC90`, streams `B2..B9`, synthesizes 16-B ReadKey Entry 1 latch at `window + 0x244`). |
| `2 → 3` | `OSDSYS` `sceCdReadConfig` | **Always refused** (even if a PS2 disc `0x14` is already spun up on soft reset). |
| `3 → 4` | `EELOADCNF` `S41` | Checks signed `disc_type` at `[0x020000DC]` via `ldrsb`: if `>= 0x12` (PS2 CD `0x12` / PS2 DVD `0x14`), increments `r4 → 4` and **fires `EELOADCNF`** (`frame_ret = 0x001FFD08`, redirects `S41_CMD+8` to `B10..B13`). Otherwise (`0xFF` NoDisc, PS1, DVD-Video, FMCB), refuses and keeps `r4 == 3`. |
| `>= 4` | Subsequent calls | Refused. |

Both `frame_ret_osd` (`0x001FFC90`) and `frame_ret_ee` (`0x001FFD08`) are read-only literals selected via `r4 << 2`, so `body` is never self-modified in RAM across soft resets.

### Clean Logo NVM Regions (`448 B` total)

| NVM Words | Size | Block(s) | Purpose |
|---|---:|---|---|
| `400..511` | `224 B` | `install_container_*_cleanlogo` | DES-ECB container (`4` ROM slots + `184 B` dual-trigger body). |
| `328..343` | `32 B` | `install_l0l1_cleanlogo` (`L0..L1`) | `payload/cleanlogo_iop.S`: `EELOADCNF` IOP `CDVDMAN` hook installer (`0x8001E43C` + `FlushIcache`) & `sceCdDecSet` trampoline (`0x00026E30` → `0x000006C0`). |
| `360..399`, `256..279` | `128 B` | `install_window_cleanlogo` (`B2..B9`) | `OSDCNF` window (`B4+12..13` stores `0x104A` for ReadKey Entry 1; `B5+4`/`B7+4` patched in RAM at runtime). |
| `280..311` | `64 B` | `install_b10b13_cleanlogo` (`B10..B13`) | `payload/cleanlogo_iop.S`: **64-byte IOP MIPS `PS2LOGO` unscrambler** (`16` MIPS insns at `0x000006C0`): hooks `CDVDMAN` `sceCdRead`, captures `key = buf[0]` on `LBA == 0` (persisted at `0x07CA`), and XORs logo bytes in-place (`buf[i] ^= key`). |

> **Known limitation (`OFF Clean (Exp)` only):** Because `B10..B13` occupies NVM words `280..311` (the DVD Player settings area, without DVD Player checksums), the built-in `rom1:DVDPLA` DVD-Video player halts with *"Play halted due to malfunction"* while `OFF Clean (Exp)` is installed. Switching back to `Skip Logo: ON` or `OFF` automatically clears `280..311` back to valid zeroed DVD Player blocks so DVD-Video and FreeDVDBoot work normally again.
