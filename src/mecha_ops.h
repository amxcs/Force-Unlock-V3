#ifndef MECHA_OPS_H
#define MECHA_OPS_H

typedef enum {
    MC_STATE_UNKNOWN = 0,
    MC_STATE_STOCK,
    MC_STATE_UNLOCKED,
    MC_STATE_INSTALLED
} mecha_state_t;

typedef struct {
    int rpc_ok;
    int supported;          /* 1 only for exact MechaCon 6.10 (06.0b / 2006-03-29 06:48) */
    unsigned char ver_hi;
    unsigned char ver_lo;
    char date_str[32];
    int usb_ok;
    char usb_root[16];      /* "mass0:/" or "mass:/" */
    int has_backup;
    char backup_name[64];
    mecha_state_t state;
} mecha_status_t;

typedef void (*mecha_progress_cb)(int pct, const char *step);

int mecha_rpc_init(void);
void mecha_refresh_status(mecha_status_t *st);

int mecha_step1_backup_unlock(const mecha_status_t *st, mecha_progress_cb cb,
                              char *err_line1, unsigned l1_sz,
                              char *err_line2, unsigned l2_sz);

int mecha_step2_install(const mecha_status_t *st, mecha_progress_cb cb,
                        char *err_line1, unsigned l1_sz,
                        char *err_line2, unsigned l2_sz);

int mecha_step3_restore(const mecha_status_t *st, mecha_progress_cb cb,
                        char *err_line1, unsigned l1_sz,
                        char *err_line2, unsigned l2_sz);

#endif
