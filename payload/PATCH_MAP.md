# Force Unlock V3 — MechaCon 6.00, 6.02, 6.04, 6.06, 6.10 & 6.12 Patch Map

The installer embeds payloads for all six Slim MechaCon revisions (`6.00`–`6.12`):
- **MechaCon 6.00** (`06.00`/`06.01` / `2004-06-21 09:53`) + **BIOS 2.00E** (`SCPH-7000x`) — `src/blobs_600.h`, `payload/body600.S` (`152 / 184 B`)
- **MechaCon 6.02** (`06.02`/`06.03` / `2004-07-20 09:04`) + **BIOS 2.00E** (`SCPH-7000x`) — `src/blobs_602.h`, `payload/body602.S` (`184 / 184 B`)
- **MechaCon 6.04** (`06.04`/`06.05` / `2004-12-10 01:30`) + **BIOS 2.00E** (`SCPH-7000x`) — `src/blobs_604.h`, `payload/body604.S` (`168 / 184 B`)
- **MechaCon 6.06** (`06.06` / `2005-04-27 09:17`) + **BIOS 2.20** (`SCPH-7500x`) — `src/blobs_606.h`, `payload/body606.S` (`160 / 184 B`)
- **MechaCon 6.10** (`06.0b` / `2006-03-29 06:48`) + **BIOS 2.20** (`SCPH-7700x`) — `src/install_blobs.h`, `payload/body610.S` (`160 / 184 B`)
- **MechaCon 6.12** (`06.0c` / `2007-01-29 03:47`) + **BIOS 2.20** (`SCPH-7900x`) / **BIOS 2.20 & 2.30** (`SCPH-9000x`) — `src/blobs_612.h`, `payload/body612.S` (`160 / 184 B`)

All `OSDCNF` IOP modules and `OSDSYS` patch targets (`0x002024D0`, `0x00202D60`) are identical across these BIOS revisions, so `install_window[128]`, `install_window_skiplogo[128]`, and `install_latch328[32]` are shared. `MechaCon 6.06` uses the exact same RAM addresses as `6.10` (only `STOCK_S41 = 0x000143D1` and the 4 ROM slot addresses differ). On `MechaCon 6.12`, MechaCon RAM addresses are shifted by `+0xD4` relative to `6.10` (`BODY_BASE = 0x02002F48`, `S41_CMD = 0x02001D48`, `WINDOW = 0x02001744`, `LATCH328 = 0x02001724`, `ReadKey = 0x020019BC`).

---

## 1. Hardware ROM Patch Slots (Header of `install_container[224]`, NVM words `400..511`)

MechaCon decrypts the 224-byte DES-ECB container on boot, loads the 4 hardware ROM patch slots below, and places the 184-byte body in RAM (`0x02002E74` on `6.06`/`6.10`, `0x02002F48` on `6.12`).

### MechaCon 6.00 (`SCPH-7000x`, BIOS 2.00E)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00035DA8` | `0x02002E61` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body600.S` (Thumb, `prefill=12`, shrunk `152 / 184 B` merged loop). |
| **1** | `0x00004E80` | `0xE7DBD00F` | `beq #0x4EA2; b #0x4E3C` | DVD vs. DVD-Video unlock: non-DVD-Video branches to `0x4E3C` (sets `0x020000FB` bit 1 for the N-cmd `0x0C` ReadKey latch path). |
| **2** | `0x0000B414` | `0x90092001` | `movs r0, #1; str r0, [sp, #0x24]` | CD classifier: reads `LBA 1` (`0x00` on PS1 CD, `0x8D` on PS2 CD) instead of `LBA 14`. |
| **3** | `0x0000B49C` | `0xDF00E7F1` | `b 0xB482; svc #0` | CD classifier: invokes `svc #0` at `0x0000B49E` → `table[0]` (`0x02002E4C`) → 16-B `svc_stub` (`0x02002E50`, checks `r1 != 0` → `movne r7, #1`). |

On `MechaCon 6.00`, `BODY_BASE = 0x02002E4C`, `S41_CMD = 0x02001C1C`, `WINDOW = 0x0200165C`, `LATCH328 = 0x0200163C`, `ReadKey = 0x02001890` (`+0x10 = 0x020018A0`), and `install_window_600[128]` targets `OSDSYS 2.00E` (`0x002024C0` `checkDVDKey` and `0x00202CD0` direct `LoadExecPS2(BOOT2, 0, NULL)`).

### MechaCon 6.02 (`SCPH-7000x`, BIOS 2.00E)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x000362F8` | `0x02002E89` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body602.S` (Thumb, `prefill=12`, `184 / 184 B` merged loop). |
| **1** | `0x00004B98` | `0x2700DF01` | `svc #1; movs r7, #0` | DVD / Open-Lid DVD-Video: `svc_dvd` (`0x02002E70`, 24 B) checks ReadKey latch `[0x020018A8]`: closed-lid boot (`!= 0`) returns to `0x4B9A` → PS2 DVD (`0x14`); open-lid COLD boot (`== 0`) returns to `0x4BD8` (`bl 0xAA3C`, UDF/`VIDEO_TS`) → DVD-Video (`0xFE`/`0xFC`). |
| **2** | `0x0000B570` | `0x90092001` | `movs r0, #1; str r0, [sp, #0x24]` | CD classifier: reads `LBA 1` (`0x00` on PS1 CD, `0x8D` on PS2 CD) instead of `LBA 14`. |
| **3** | `0x0000B600` | `0xDF00E7F1` | `b 0xB5E6; svc #0` | CD classifier: invokes `svc #0` at `0x0000B602` → `table[0]` (`0x02002E54`) → 20-B `svc_stub` (`0x02002E5C`, checks `[r1] != 0` → `movne r7, #0`). |

On `MechaCon 6.02`, `BODY_BASE = 0x02002E54`, `S41_CMD = 0x02001C24`, `WINDOW = 0x02001658`, `LATCH328 = 0x02001638`, `ReadKey = 0x02001898` (`+0x10 = 0x020018A8`), and it shares `install_window_600[128]` (`OSDSYS 2.00E`).

### MechaCon 6.04 (`SCPH-7000x`, BIOS 2.00E)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00036DF8` | `0x02002E95` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body604.S` (Thumb, `prefill=12`, `18/16/19 cyc/B`, `168 / 184 B`). |
| **1** | `0x00004EBC` | `0xE7A8BC01` | `pop {r0}; b #0x4E12` | DVD vs. DVD-Video unlock (0 B in `body604.S`): `r0 == 0/1` (DVD-Video / FreeDVDBoot) still take stock paths `0x4EC4`/`0x4ED8`; non-DVD-Video branches to `0x4E12`. |
| **2** | `0x0000B868` | `0x90092004` | `movs r0, #4; str r0, [sp, #0x24]` | CD classifier: reads `LBA 4` instead of `LBA 14`. |
| **3** | `0x0000B8FC` | `0xAB00DF00` | `svc #0; add r3, sp, #0` | CD classifier (Variant B2): invokes `svc #0` at `0x0000B8FC` right after `ldr r0, =0x03600030` → 32-B `svc_stub` (`0x02002E74`, `adds pc, lr, #0x88` → `0x0000B986`). |

On `MechaCon 6.04`, `BODY_BASE = 0x02002E70`, `S41_CMD = 0x02001C70`, `WINDOW = 0x0200166C`, `LATCH328 = 0x0200164C`, `ReadKey = 0x020018E4` (`+0x10 = 0x020018F4`), `LID_WORD = 0x02000224`, and it shares `install_window_600[128]` (`OSDSYS 2.00E`).

### MechaCon 6.06 (`SCPH-7500x`)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00037190` | `0x02002E99` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body606.S` (Thumb). |
| **1** | `0x00004ED0` | `0xE7A8BC01` | `pop {r0}; b #0x4E26` | DVD vs. DVD-Video unlock (0 B in `body606.S`): `r0 == 0/1` still take stock paths; non-DVD-Video branches to `0x4E26`. |
| **2** | `0x0000B9AC` | `0x90092004` | `movs r0, #4; str r0, [sp, #0x24]` | CD classifier: reads `LBA 4` instead of `LBA 14`. |
| **3** | `0x0000BA40` | `0xAB00DF00` | `svc #0; add r3, sp, #0` | CD classifier (Variant B1): invokes `svc #0` at `0x0000BA40` right after `ldr r0, =0x03600030` → `svc_stub` (`0x02002E78`). |

### MechaCon 6.10 (`SCPH-7700x`)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00037204` | `0x02002E99` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body610.S` (Thumb). |
| **1** | `0x00004EF4` | `0xE7A8BC01` | `pop {r0}; b #0x4E4A` | DVD vs. DVD-Video unlock (0 B in `body610.S`): `r0 == 0/1` (DVD-Video / FreeDVDBoot) still take stock paths `0x4EFC`/`0x4F10`; non-DVD-Video branches to `0x4E4A`. |
| **2** | `0x0000BA10` | `0x90092004` | `movs r0, #4; str r0, [sp, #0x24]` | CD classifier: reads `LBA 4` instead of `LBA 14`. |
| **3** | `0x0000BAA4` | `0xAB00DF00` | `svc #0; add r3, sp, #0` | CD classifier (Variant B1): invokes `svc #0` at `0x0000BAA4` right after `ldr r0, =0x03600030` → `svc_stub` (`0x02002E78`). |

### MechaCon 6.12 (`SCPH-7900x` / `SCPH-9000x`)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00038028` | `0x02002F6D` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body612.S` (Thumb). |
| **1** | `0x00004ECC` | `0xE7A8BC01` | `pop {r0}; b #0x4E22` | DVD vs. DVD-Video unlock (0 B in `body612.S`): `r0 == 0/1` still take stock paths; non-DVD-Video branches to `0x4E22`. |
| **2** | `0x0000B9A0` | `0x90092004` | `movs r0, #4; str r0, [sp, #0x24]` | CD classifier: reads `LBA 4` instead of `LBA 14`. |
| **3** | `0x0000BA34` | `0xAB00DF00` | `svc #0; add r3, sp, #0` | CD classifier (Variant B1): invokes `svc #0` at `0x0000BA34` right after `ldr r0, =0x03600030` → `svc_stub` (`0x02002F4C`). |

---

## 2. Container Body (`payload/body610.S`, `160 / 184 B` Variant B2 at `0x02002E74`)

| Offset | RAM Address | Size | Component |
|---|---|---:|---|
| `+0x00` | `0x02002E74` | `4 B` | `table[0]` pointer to `svc_stub` (`0x02002E78`) for ROM SVC dispatcher (`0x000369B4`). |
| `+0x04` | `0x02002E78` | `32 B` | `svc_stub` (ARM, 8 insns, 15 cyc): `ldr r1, [sp], #52` reuses caller `r0 = 0x03600030` and reclaims `sp_svc`; sets `0x03600089 = 0x24` (`LBA 4` `"ce"`), reads 16-bit `ldrh r0, [r1, #4]` (`0x6365`), `movne r7, #0`, fused atomic Thumb return `adds pc, lr, #0x88` → `0x0000BB2E`. |
| `+0x24` | `0x02002E98` | `124 B` | `sender_entry` (Thumb, `104 B` code + `20 B` pool): `S41_CMD` filter (`0x02000101`), derived `LID_WORD` (`MAGIC_INIT + 0xFF + 0x24`), Task 3 `r4` Reset detection, stock `S41` setup (`offset=0x20, blocks=8`), 116-byte stream to IOP `stage1` (`movs r2, #0` counter `0..115`, `subs r1, #0x80` `BUSY` clear, `PACE=2`), and 32-byte ReadKey RAM latch copy. |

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
