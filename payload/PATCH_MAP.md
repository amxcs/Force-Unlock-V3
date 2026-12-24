# Force Unlock V3 — MechaCon 6.00, 6.06, 6.10 & 6.12 Patch Map

The installer embeds payloads for four hardware-verified targets:
- **MechaCon 6.00** (`06.00`/`06.01` / `2004-06-21 09:53`) + **BIOS 2.00E** (`SCPH-7000x`) — `src/blobs_600.h`, `payload/body600.S`
- **MechaCon 6.06** (`06.06` / `2005-04-27 09:17`) + **BIOS 2.20** (`SCPH-7500x`) — `src/blobs_606.h`, `payload/body606.S`
- **MechaCon 6.10** (`06.0b` / `2006-03-29 06:48`) + **BIOS 2.20** (`SCPH-7700x`) — `src/install_blobs.h`, `payload/body.S`
- **MechaCon 6.12** (`06.0c` / `2007-01-29 03:47`) + **BIOS 2.20** (`SCPH-7900x`) / **BIOS 2.20 & 2.30** (`SCPH-9000x`) — `src/blobs_612.h`, `payload/body612.S`

All `OSDCNF` IOP modules and `OSDSYS` patch targets (`0x002024D0`, `0x00202D60`) are identical across these BIOS revisions, so `install_window[128]`, `install_window_skiplogo[128]`, and `install_latch328[32]` are shared. `MechaCon 6.06` uses the exact same RAM addresses as `6.10` (only `STOCK_S41 = 0x000143D1` and the 4 ROM slot addresses differ). On `MechaCon 6.12`, MechaCon RAM addresses are shifted by `+0xD4` relative to `6.10` (`BODY_BASE = 0x02002F48`, `S41_CMD = 0x02001D48`, `WINDOW = 0x02001744`, `LATCH328 = 0x02001724`, `ReadKey = 0x020019BC`).

---

## 1. Hardware ROM Patch Slots (Header of `install_container[224]`, NVM words `400..511`)

MechaCon decrypts the 224-byte DES-ECB container on boot, loads the 4 hardware ROM patch slots below, and places the 184-byte body in RAM (`0x02002E74` on `6.06`/`6.10`, `0x02002F48` on `6.12`).

### MechaCon 6.00 (`SCPH-7000x`, BIOS 2.00E)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00035DA8` | `0x02002E61` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body600.S` (Thumb, exact 17 cyc/B split-loop). |
| **1** | `0x00004E80` | `0xE7DBD00F` | `beq #0x4EA2; b #0x4E3C` | DVD vs. DVD-Video unlock: non-DVD-Video branches to `0x4E3C` (sets `0x020000FB` bit 1 for the N-cmd `0x0C` ReadKey latch path). |
| **2** | `0x0000B414` | `0x90092001` | `movs r0, #1; str r0, [sp, #0x24]` | CD classifier: reads `LBA 1` (`0x00` on PS1 CD, `0x8D` on PS2 CD) instead of `LBA 14`. |
| **3** | `0x0000B49C` | `0xDF00E7F1` | `b 0xB482; svc #0` | CD classifier: invokes `svc #0` at `0x0000B49E` → `table[0]` (`0x02002E4C`) → 16-B `svc_stub` (`0x02002E50`, checks `r1 != 0` → `movne r7, #1`). |

On `MechaCon 6.00`, `BODY_BASE = 0x02002E4C`, `S41_CMD = 0x02001C1C`, `WINDOW = 0x0200165C`, `LATCH328 = 0x0200163C`, `ReadKey = 0x02001890` (`+0x10 = 0x020018A0`), and `install_window_600[128]` targets `OSDSYS 2.00E` (`0x002024C0` `checkDVDKey` and `0x00202CD0` direct `LoadExecPS2(BOOT2, 0, NULL)`).

### MechaCon 6.06 (`SCPH-7500x`)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00037190` | `0x02002EA9` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body606.S` (Thumb). |
| **1** | `0x00004ED0` | `0xE7A8BC01` | `pop {r0}; b #0x4E26` | DVD vs. DVD-Video unlock (0 B in `body606.S`): `r0 == 0/1` still take stock paths; non-DVD-Video branches to `0x4E26`. |
| **2** | `0x0000B9AC` | `0x90092004` | `movs r0, #4; str r0, [sp, #0x24]` | CD classifier: reads `LBA 4` instead of `LBA 14`. |
| **3** | `0x0000BA3C` | `0xDF00E7F1` | `b 0xBA22; svc #0` | CD classifier: invokes `svc #0` at `0x0000BA3E` → `table[0]` (`0x02002E74`) → `svc_stub` (`0x02002E78`). |

### MechaCon 6.10 (`SCPH-7700x`)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00037204` | `0x02002EA9` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body.S` (Thumb). |
| **1** | `0x00004EF4` | `0xE7A8BC01` | `pop {r0}; b #0x4E4A` | DVD vs. DVD-Video unlock (0 B in `body.S`): `r0 == 0/1` (DVD-Video / FreeDVDBoot) still take stock paths `0x4EFC`/`0x4F10`; non-DVD-Video branches to `0x4E4A`. |
| **2** | `0x0000BA10` | `0x90092004` | `movs r0, #4; str r0, [sp, #0x24]` | CD classifier: reads `LBA 4` instead of `LBA 14`. |
| **3** | `0x0000BAA0` | `0xDF00E7F1` | `b 0xBA86; svc #0` | CD classifier: invokes `svc #0` at `0x0000BAA2` → `table[0]` (`0x02002E74`) → `svc_stub` (`0x02002E78`). |

### MechaCon 6.12 (`SCPH-9000x`)

| Slot | ROM Address | Patch Word (LE) | Disassembly | Purpose |
|---:|---|---|---|---|
| **0** | `0x00038028` | `0x02002F7D` | `sender_entry \| 1` | Redirects `SCMD 0x41` (`ReadConfig`) to `sender_entry` in `body612.S` (Thumb). |
| **1** | `0x00004ECC` | `0xE7A8BC01` | `pop {r0}; b #0x4E22` | DVD vs. DVD-Video unlock (0 B in `body612.S`): `r0 == 0/1` still take stock paths; non-DVD-Video branches to `0x4E22`. |
| **2** | `0x0000B9A0` | `0x90092004` | `movs r0, #4; str r0, [sp, #0x24]` | CD classifier: reads `LBA 4` instead of `LBA 14`. |
| **3** | `0x0000BA30` | `0xDF00E7F1` | `b 0xBA16; svc #0` | CD classifier: invokes `svc #0` at `0x0000BA32` → `table[0]` (`0x02002F48`) → `svc_stub` (`0x02002F4C`). |

---

## 2. Container Body (`payload/body.S`, `184 / 184 B` at `0x02002E74`)

| Offset | RAM Address | Size | Component |
|---|---|---:|---|
| `+0x00` | `0x02002E74` | `4 B` | `table[0]` pointer to `svc_stub` (`0x02002E78`) for ROM SVC dispatcher (`0x000369B4`). |
| `+0x04` | `0x02002E78` | `48 B` | `svc_stub` (ARM, 0 literals): sets CD buffer byte pointer `0x03600089 = 0x24` (`raw+0x24` = `user+0x0C` in `LBA 4`), reads `"ce"` from `"Licensed  by"` via `0x03600034/35` → PS1 (`r0 = 1`) vs. PS2 CD (`r0 = 0`), returns to `0x0000BB2E`. |
| `+0x34` | `0x02002EA8` | `132 B` | `sender_entry` (Thumb): `LID_GUARD` (`0x02000224` bit 6), `S41_CMD` filter (`0x02000101`), Task 3 `r4` Reset detection, stock `S41` setup (`offset=0x20, blocks=8`), 116-byte stream to IOP `stage1` (`BUSY` clear + `PACE=2`), and 32-byte ReadKey RAM latch copy. |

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
