# Force Unlock V3

[![Ko-fi](https://img.shields.io/badge/Ko--fi-amxcs-ff5e5b?logo=kofi&logoColor=white)](https://ko-fi.com/amxcs)

A permanent MechaCon NVM patch and GUI installer for the PlayStation 2 that unlocks booting burned discs directly from the **stock PS2 Browser**, with **no external loader** required.

## Compatibility

> **Supported & Hardware-Verified:**
> - **MechaCon 6.00** (`06.00`/`06.01` / `2004-06-21 09:53`) — **`SCPH-7000x`** (BIOS 2.00E)
> - **MechaCon 6.02** (`06.02`/`06.03` / `2004-07-20 09:04`) — **`SCPH-7000x`** (BIOS 2.00E)
> - **MechaCon 6.06** (`06.06` / `2005-04-27 09:17`) — **`SCPH-7500x`** (BIOS 2.20)
> - **MechaCon 6.10** (`06.0b` / `2006-03-29 06:48`) — **`SCPH-7700x`** (BIOS 2.20)
> - **MechaCon 6.12** (`06.0c` / `2007-01-29 03:47`) — **`SCPH-9000x`** (BIOS 2.20 / 2.30)
>
> **Supported (NOT YET TESTED on a real console — Unicorn-verified only):**
> - **MechaCon 5.00** (`05.00`/`05.01` / `2003-01-20 15:28`) — **`SCPH-50000`** (BIOS 1.70 / 1.90)
> - **MechaCon 5.02** (`05.02`/`05.03` / `2003-03-05 22:40`) — **`SCPH-5000x`** (BIOS 1.70 / 1.90)
> - **MechaCon 5.04** (`05.04`/`05.05` / `2003-04-08 23:27`) — **`SCPH-5000x`** (BIOS 1.70 / 1.90)
> - **MechaCon 5.06** (`05.06`/`05.07` / `2003-06-25 23:03`) — **`SCPH-5000x`** (BIOS 1.90)
> - **MechaCon 5.06MX** (`05.06`/`05.07` / `2004-04-06 13:05`) — **`SCPH-5000x`** (BIOS 1.90)
> - **MechaCon 5.12** (`05.0c`/`05.0d` / `2003-11-20 20:05`) — **`SCPH-5000x`** (BIOS 1.90)
> - **MechaCon 6.04** (`06.04`/`06.05` / `2004-12-10 01:30`) — **`SCPH-7000x`** (BIOS 2.00E)
> - **MechaCon 6.12** (`06.0c` / `2007-01-29 03:47`) — **`SCPH-7900x`** (BIOS 2.20)
>
> *None of the above Unicorn-verified revisions have been tested on real hardware yet. Always keep your mandatory USB NVM backup; hold **Eject** during boot (`SCPH-5000x`) or boot with the **disc lid open** (`SCPH-7000x` / `SCPH-7900x`) to bypass the patch if recovery is needed.*
>
> The installer automatically detects the console's MechaCon version and build date and refuses to write to unsupported revisions.
>
> **Testing Note:** I have personally tested Force Unlock V3 only on **PAL** consoles (`SCPH-70004`, `75004`, `77004`, `90004`). If you run into an incompatibility on another region or model (e.g., NTSC-U/C or NTSC-J), I cannot reliably debug or fix it without having the hardware in hand — if you want support for a specific revision or region, feel free to reach out to send a console by mail for testing.

## Features

Unlocks direct playback and booting from the **stock PS2 Browser**:

- **PS1 / PS2 CD** (USA / EU / JP)
- **PS2 DVD-R** (USA / EU / JP, **non-master-patched**)
- **DVD-Video** (including **FreeDVDBoot** discs)
- **Audio CDs**
- **PS2LOGO Modes (`Square` toggle on `6.06` / `6.10` / `6.12`):** **Skip Logo: ON** (default), **Skip Logo: OFF** (stock `rom0:PS2LOGO` for full Deckard `XPARAM` compatibility), or **Clean Logo (Experimental)** (clean PS2 boot logo).
- **MC0 Boot Mode (`Square` toggle on MechaCon `6.00` / `SCPH-7000x`, BIOS `2.00E`):**
  - 384-byte NVM footprint (preserves factory Sony `Slot 1`).
  - Automatically installs `mc0:/FU3.ELF` to Memory Card Slot 1 during Step 2.
  - Loads resident MechaCon SRAM patches on cold boot for **Clean All-Region PlayStation 2 Logo** (both PAL and NTSC discs), full PS2 DVD-R / PS2 CD-R / PS1 CD-R unlock, and **automatic `mc0:/BOOT/BOOT.ELF` launch** on both cold boot and hardware Reset.
  - **Resident after single boot:** once `mc0:/FU3.ELF` has booted once after power-on, the Memory Card can be removed — all MechaCon patches and Clean All-Region PS2LOGO stay active in SRAM across hardware resets until AC power is unplugged.
  - Hold any face button (**Cross / Circle / Triangle / Square**) during boot or reset to skip `BOOT.ELF` and enter the stock PS2 Browser (with Clean All-Region PS2LOGO still active).
  - Booting from cold without a Memory Card (or with the disc lid open) falls back cleanly to stock behavior.

### Safety & Recovery
- **Mandatory Per-Console NVM Backup:** saves a verified 1024-byte `nvm_backup_<ver>_<serial>.bin` (e.g. `nvm_backup_6.10_3150005.bin` or `nvm_backup_6.12_8565821.bin`) to USB before making any changes (never overwrites an existing primary backup).
- **Full Restore with Serial Verification:** restores the original NVM from USB and refuses to flash a backup whose serial number does not match the console.
- **Hardware Recovery Guard:** booting with the disc lid open (Slim `SCPH-7000x`–`9000x`) or holding the **Eject** button during boot (Fat `SCPH-5000x`) bypasses the patch and falls back to 100% stock MechaCon behavior for safe recovery.

## Installation (2-Step Process)

1. Download `ForceUnlockV3.elf` from [Releases](https://github.com/amxcs/Force-Unlock-V3/releases), copy it to the root of a **FAT32 USB drive**, and launch it on your PS2 (e.g., via wLaunchELF).
2. **Step 1 — `1. Full NVM Backup + Unlock`:**
   - Creates a verified `nvm_backup_<ver>_<serial>.bin` on USB and unlocks `WriteNVM`.
   - When finished, **unplug AC power** (full cold reboot).
3. **Step 2 — `2. Install Force Unlock V3`:**
   - Launch `ForceUnlockV3.elf` again, optionally press **Square (□)** to cycle the mode (**Skip Logo: ON** / **Skip Logo: OFF** / **Clean Logo (Experimental)** on `6.06`/`6.10`/`6.12`, or **Skip Logo: ON** / **MC0 Boot** on `6.00`), and select Step 2 (Step 1 will be marked completed).
   - Installs and verifies Force Unlock V3 in NVM (and automatically copies `FU3.ELF` to `mc0:/FU3.ELF` when installing **MC0 Boot**).
   - When finished, **unplug AC power** (full cold reboot).

### Restoring Original NVM
- Place your `nvm_backup_<ver>_<serial>.bin` (or legacy `nvm_backup_original.bin`) on the root of your FAT32 USB drive.
- Run **Step 1 (Unlock)** → **unplug AC power** → launch `ForceUnlockV3.elf` → select **Restore Original NVM** → **unplug AC power**.

## Known Limitations
- **Skip PS2LOGO, Clean Logo (Experimental) & Deckard (`XPARAM`) compatibility (`6.06` / `6.10` / `6.12`):** On Deckard models (`SCPH-7500x` / `7700x` / `7900x` / `9000x`), `rom0:PS2LOGO` applies the `XPARAM` Deckard compatibility configs for specific games. Because skipping `PS2LOGO` bypasses those configs, **Square (□)** in Step 2 cycles through three modes on all Deckard revisions (`6.06`, `6.10`, `6.12`):
  - **Skip Logo: ON (default):** Cleanly skips the scrambled **PlayStation 2** boot logo screen on burned discs.
  - **Skip Logo: OFF (Stock):** Runs `rom0:PS2LOGO` normally for full Deckard `XPARAM` game compatibility (the boot logo on burned PS2 discs appears scrambled, which is purely cosmetic — games still load normally).
  - **Clean Logo (Experimental):** Runs `rom0:PS2LOGO` normally (full Deckard `XPARAM` compatibility) and restores the clean **PlayStation 2** boot logo on burned discs (`6.06` / `6.10` / `6.12`). **DVD Player (DVD-Video) does not work in this mode** — switch to **Skip Logo: ON** or **OFF** if you need DVD-Video playback or hit any issues.
  - On **MechaCon 6.00 (`SCPH-7000x`, BIOS 2.00E)**, **Square (□)** toggles between **Skip Logo: ON** (384 B NVM, standalone, no MC required) and **MC0 Boot** (384 B NVM + `mc0:/FU3.ELF` for Clean All-Region PS2LOGO and `mc0:/BOOT/BOOT.ELF` auto-boot).
  - On other non-Deckard models (**MechaCon 5.00–5.12** and **6.02–6.04**), there is a real R3000A IOP (no Deckard), so **Skip Logo** is always active and does not affect Deckard patches.
- **DVD-Video on MechaCon 6.02 (`SCPH-7000x`):** Because all 4 of MechaCon 6.02's hardware ROM patch slots (`180 / 184 B` container body) are occupied by the S41 sender, Open-Lid DVD handler, and CD classifier, DVD-Video playback uses **Open-Lid Boot**: power on from **COLD** with the disc lid open (stock boot), then insert the DVD-Video disc and close the lid. Booting with the lid closed unlocks PS2 DVD-R, PS2 CD, and PS1 CD as normal.
- **Cross-region PS1 on `SCPH-5000x` (`5.00`–`5.12`) & `SCPH-7000x` (`6.00`–`6.04`):** These models use a real R3000A IOP in hardware PS1 mode, whose PS1 BIOS checks the disc's LBA 4 license string against the console region. Same-region burned PS1 discs boot directly from the stock browser; out-of-region PS1 discs require either LBA 4 region-patching before burning or launching via a PS1 loader such as DKWDRV.
- **Hardware modchips (Modbo / Matrix Infinity, etc.):** Force Unlock V3 is incompatible with installed hardware modchips. Even when "disabled" in software (e.g., holding START on boot), a modchip still intercepts the early BIOS/CDVD boot sequence and prevents the `OSDSYS` patch from triggering (resulting in a red screen). The modchip must be physically removed or disconnected for Force Unlock V3 to work.
- **Factory Sony NVM patches:** Dragon MechaCon hardware provides only 4 ROM patch slots, all of which are used by Force Unlock V3. On revisions that ship with factory Sony ROM patches in NVM words `400..511` (e.g. `5.04`, `5.12`, `6.00`, `6.02`, `6.04`, `6.10`), installing Force Unlock V3 overwrites those factory patches. You can restore them 100% identically at any time using **Restore Original NVM** and your USB backup.

## Building from Source

Requires the [PS2DEV](https://github.com/ps2dev/ps2dev) toolchain with `gsKit` and `FreeType2`:

```bash
# Optional: rebuild IOP RPC proxy
make -C iop
bin2c iop/irx/fu3proxy.irx src/fu3proxy_irx.c fu3proxy_irx

# Build ForceUnlockV3.elf
make -C src
```

## Credits
- **[MechaPwn](https://github.com/MechaResearch/MechaPwn)** — MechaCon NVM research and Retail-DEX region tables.
- **[OSDMenu](https://github.com/pcm720/OSDMenu)** — `PS2LOGO` unscrambling technique used for Clean All-Region PS2LOGO.

## Disclaimer
Modifying MechaCon NVM carries inherent risk. Always keep a safe copy of your `nvm_backup_<ver>_<serial>.bin` off the console before proceeding. Use at your own risk.

## Support

If Force Unlock V3 was useful to you, you can
[buy me a coffee](https://ko-fi.com/amxcs).
