#ifndef MECHA_OPS_H
#define MECHA_OPS_H

typedef enum {
    MC_STATE_UNKNOWN = 0,
    MC_STATE_STOCK,
    MC_STATE_UNLOCKED,
    MC_STATE_INSTALLED_288
} mecha_state_t;

typedef enum {
    LOGO_MODE_SKIP = 0,     /* Skip Logo: ON (direct LoadExecPS2) */
    LOGO_MODE_STOCK = 1,    /* Skip Logo: OFF (stock PS2LOGO, scrambled on burned discs) */
    LOGO_MODE_CLEAN = 2,    /* Skip Logo: OFF Clean (Experimental) — 6.06/6.10/6.12 IOP unscramble */
    LOGO_MODE_MC0_BOOT = 3  /* MC0 Boot: mc0:FU3.ELF (Experimental) — 6.00 (BIOS 2.00E) */
} logo_mode_t;

#define MC_REGION_COUNT 9

typedef struct {
    int rpc_ok;
    int supported;          /* 1 = 6.10 (7700x), 2 = 6.12 (9000x), 3 = 6.06 (7500x),
                             * 4 = 6.00/6.01 (7000x, BIOS 2.00E), 5 = 6.02/6.03 (7000x, BIOS 2.00E),
                             * 6 = 6.04/6.05 (7000x, BIOS 2.00E), 7 = 5.12/5.13 (5000x, BIOS 1.90),
                             * 8 = 5.06/5.07 (5000x, BIOS 1.90), 9 = 5.06MX (5000x, BIOS 1.90),
                             * 10 = 5.04/5.05 (5000x, BIOS 1.70/1.90), 11 = 5.02/5.03 (5000x, BIOS 1.70/1.90),
                             * 12 = 5.00/5.01 (50000, BIOS 1.70/1.90) */
    unsigned char ver_region; /* g_reply.out[0] from SCMD 0x00 (MechaCon region byte) */
    unsigned char ver_hi;
    unsigned char ver_lo;
    unsigned serial;        /* 24-bit console serial from NVM words 250..251 (0x1F4..0x1F6) */
    char bios_ver[8];       /* First 4 chars of rom0:ROMVER (e.g. "0170", "0190", "0200") */
    char bios_region;       /* 5th char of rom0:ROMVER (e.g. 'E', 'A', 'J', 'H', 'C') */
    char cur_region[16];    /* Current console region from NVM 192..195 (or ROMVER on Fat) */
    char date_str[32];
    int usb_ok;
    char usb_root[16];      /* "mass0:/" or "mass:/" */
    int has_backup;
    char backup_name[64];
    char default_backup_name[64];
    mecha_state_t state;
} mecha_status_t;

typedef void (*mecha_progress_cb)(int pct, const char *step);

const char *mecha_region_name(int region_idx);

int mecha_rpc_init(void);
void mecha_refresh_status(mecha_status_t *st);

int mecha_step1_backup_unlock(const mecha_status_t *st, mecha_progress_cb cb,
                              char *err_line1, unsigned l1_sz,
                              char *err_line2, unsigned l2_sz);

int mecha_step2_install(const mecha_status_t *st, logo_mode_t logo_mode, int region_idx,
                        mecha_progress_cb cb,
                        char *err_line1, unsigned l1_sz,
                        char *err_line2, unsigned l2_sz);

int mecha_step3_restore(const mecha_status_t *st, mecha_progress_cb cb,
                        char *err_line1, unsigned l1_sz,
                        char *err_line2, unsigned l2_sz);

#endif
