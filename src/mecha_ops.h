#ifndef MECHA_OPS_H
#define MECHA_OPS_H

typedef enum {
    MC_STATE_UNKNOWN = 0,
    MC_STATE_STOCK,
    MC_STATE_UNLOCKED,
    MC_STATE_INSTALLED_288
} mecha_state_t;

typedef struct {
    int rpc_ok;
    int supported;          /* 1 = 6.10 (7700x), 2 = 6.12 (9000x), 3 = 6.06 (7500x),
                             * 4 = 6.00/6.01 (7000x, BIOS 2.00E), 5 = 6.02/6.03 (7000x, BIOS 2.00E),
                             * 6 = 6.04/6.05 (7000x, BIOS 2.00E) */
    unsigned char ver_hi;
    unsigned char ver_lo;
    unsigned serial;        /* 24-bit console serial from NVM words 250..251 (0x1F4..0x1F6) */
    char date_str[32];
    int usb_ok;
    char usb_root[16];      /* "mass0:/" or "mass:/" */
    int has_backup;
    char backup_name[64];
    char default_backup_name[64];
    mecha_state_t state;
} mecha_status_t;

typedef void (*mecha_progress_cb)(int pct, const char *step);

int mecha_rpc_init(void);
void mecha_refresh_status(mecha_status_t *st);

int mecha_step1_backup_unlock(const mecha_status_t *st, mecha_progress_cb cb,
                              char *err_line1, unsigned l1_sz,
                              char *err_line2, unsigned l2_sz);

int mecha_step2_install(const mecha_status_t *st, int skip_logo, mecha_progress_cb cb,
                        char *err_line1, unsigned l1_sz,
                        char *err_line2, unsigned l2_sz);

int mecha_step3_restore(const mecha_status_t *st, mecha_progress_cb cb,
                        char *err_line1, unsigned l1_sz,
                        char *err_line2, unsigned l2_sz);

#endif
