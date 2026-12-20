# Force Unlock V3

[![Ko-fi](https://img.shields.io/badge/Ko--fi-amxcs-ff5e5b?logo=kofi&logoColor=white)](https://ko-fi.com/amxcs)

A permanent MechaCon NVM patch and GUI installer for the PlayStation 2 that unlocks booting burned discs directly from the **stock PS2 Browser**, with **no external loader** required.

## Compatibility

> **Currently supported:** **MechaCon 6.10** (`SCPH-7700x`) only.  
> The installer automatically verifies the console's MechaCon version and build date and refuses to write to unsupported revisions.

## Features

Unlocks direct playback and booting from the **stock PS2 Browser**:

- **PS1 / PS2 CD** (USA / EU / JP)
- **PS2 DVD-R** (USA / EU / JP, **non-master-patched**)
- **DVD-Video** (including **FreeDVDBoot** discs)
- **Audio CDs**

### Safety & Recovery
- **Mandatory Full NVM Backup:** saves a verified 1024-byte `nvm_backup_original.bin` to USB before making any changes (never overwrites an existing original backup).
- **Full Restore:** restores the original NVM from USB.
- **Hardware Lid Guard:** booting with the disc lid open bypasses the patch and falls back to 100% stock MechaCon behavior for safe recovery.

## Installation (2-Step Process)

1. Download `ForceUnlockV3.elf` from [Releases](https://github.com/amxcs/Force-Unlock-V3/releases), copy it to the root of a **FAT32 USB drive**, and launch it on your PS2 (e.g., via wLaunchELF).
2. **Step 1 — `1. Full NVM Backup + Unlock`:**
   - Creates a verified `nvm_backup_original.bin` on USB and unlocks `WriteNVM`.
   - When finished, **unplug AC power** (full cold reboot).
3. **Step 2 — `2. Install Force Unlock V3`:**
   - Launch `ForceUnlockV3.elf` again and select Step 2 (Step 1 will be marked completed).
   - Installs and verifies Force Unlock V3 in NVM.
   - When finished, **unplug AC power** (full cold reboot).

### Restoring Original NVM
- Place your `nvm_backup_original.bin` on the root of your FAT32 USB drive.
- Run **Step 1 (Unlock)** → **unplug AC power** → launch `ForceUnlockV3.elf` → select **Restore Original NVM** → **unplug AC power**.

## Known Limitations
- On burned PS2 discs, the **PlayStation 2** boot logo may appear scrambled due to retail CDVD key register hardware restrictions; games themselves load and run normally.

## Building from Source

Requires the [PS2DEV](https://github.com/ps2dev/ps2dev) toolchain with `gsKit` and `FreeType2`:

```bash
# Optional: rebuild IOP RPC proxy
make -C iop
bin2c iop/irx/pmapproxy.irx src/pmapproxy_irx.c pmapproxy_irx

# Build ForceUnlockV3.elf
make -C src
```

## Disclaimer
Modifying MechaCon NVM carries inherent risk. Always keep a safe copy of your `nvm_backup_original.bin` off the console before proceeding. Use at your own risk.

## Support

If Force Unlock V3 was useful to you, you can
[buy me a coffee](https://ko-fi.com/amxcs).
