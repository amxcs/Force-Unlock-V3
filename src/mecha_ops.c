#include "mecha_ops.h"
#include "protocol.h"
#include "install_blobs.h"
#include "blobs_606.h"
#include "blobs_612.h"
#include "blobs_600.h"
#include "blobs_602.h"
#include "blobs_604.h"
#include "blobs_512.h"
#include "blobs_506.h"
#include "blobs_506mx.h"
#include "blobs_504.h"
#include "blobs_502.h"
#include "blobs_500.h"
#include "blobs_skiplogo.h"
#include "blobs_cleanlogo.h"
#include "blobs_600_mc0boot.h"

#include <errno.h>
#include <fcntl.h>
#include <kernel.h>
#include <libmc.h>
#include <sifrpc.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* PS2 libmc / FIO open flags (distinct from newlib <fcntl.h> O_RDONLY=0, O_WRONLY=1!) */
#define MC_O_RDONLY 0x0001
#define MC_O_WRONLY 0x0002
#define MC_O_CREAT  0x0200
#define MC_O_TRUNC  0x0400

extern unsigned char fu3_elf_blob[];
extern unsigned int size_fu3_elf_blob;

#define TICKS_MS 147456u

static SifRpcClientData_t g_proxy;
static unsigned char g_rpcbuf[sizeof(fu3_rpc_t)] __attribute__((aligned(64)));
static fu3_rpc_t g_reply;
static char g_usb_root[16];
static unsigned char g_nvm_before[1024];
static unsigned char g_nvm_orig_backup[1024];
static int g_has_orig_backup;

static unsigned g_elapsed, g_rem, g_last_tick;

static unsigned ticks(void) {
    unsigned v;
    __asm__ volatile("mfc0 %0, $9" : "=r"(v));
    return v;
}

static unsigned ms(void) {
    unsigned v = ticks(), d = v - g_last_tick;
    g_last_tick = v;
    g_elapsed += d / TICKS_MS;
    g_rem += d % TICKS_MS;
    g_elapsed += g_rem / TICKS_MS;
    g_rem %= TICKS_MS;
    return g_elapsed;
}

static void pause_ms(unsigned n) {
    unsigned t = ms();
    while (ms() - t < n) {}
}

int mecha_rpc_init(void) {
    int tries;
    memset(&g_proxy, 0, sizeof(g_proxy));
    for (tries = 0; tries < 200; tries++) {
        if (SifBindRpc(&g_proxy, FU3_RPC, 0) >= 0 && g_proxy.server)
            return 0;
        pause_ms(20);
    }
    return -1;
}

static int rpc_call(unsigned op, const void *in, unsigned len, unsigned timeout) {
    unsigned t = ms();
    memset(&g_reply, 0, sizeof(g_reply));
    g_reply.magic = FU3_MAGIC;
    g_reply.length = (unsigned char)len;
    if (len) memcpy(g_reply.in, in, len);
    memcpy(g_rpcbuf, &g_reply, sizeof(g_reply));
    if (SifCallRpc(&g_proxy, op, SIF_RPC_M_NOWAIT, g_rpcbuf, sizeof(g_reply),
                   g_rpcbuf, sizeof(g_reply), NULL, NULL) < 0)
        return 0;
    while (SifCheckStatRpc(&g_proxy)) {
        if (ms() - t > timeout) return 0;
        pause_ms(1);
    }
    memcpy(&g_reply, (void *)UNCACHED_SEG(g_rpcbuf), sizeof(g_reply));
    return g_reply.magic == FU3_MAGIC;
}

static int read_word(unsigned a, unsigned *v) {
    unsigned char in[2] = { (unsigned char)(a >> 8), (unsigned char)a };
    int tries;
    for (tries = 0; tries < 20; tries++) {
        if (!rpc_call(FU3_READ, in, 2, 3000) || g_reply.refused) return 0;
        if (g_reply.result && g_reply.out[0] == 0) {
            *v = ((unsigned)g_reply.out[1] << 8) | g_reply.out[2];
            return 1;
        }
        if (g_reply.out[0] != 1) return 0;
        pause_ms(10);
    }
    return 0;
}

static int write_word(unsigned a, unsigned value) {
    unsigned char in[4] = {
        (unsigned char)(a >> 8), (unsigned char)a,
        (unsigned char)(value >> 8), (unsigned char)value
    };
    int tries;
    for (tries = 0; tries < 200; tries++) {
        if (!rpc_call(FU3_WRITE, in, 4, 3000) || g_reply.refused) return 0;
        if (g_reply.result && g_reply.out[0] == 0) return 1;
        if (g_reply.out[0] != 1) return 0;
        pause_ms(1);
    }
    return 0;
}

static int read_image(unsigned char img[1024], mecha_progress_cb cb, int p0, int p1, const char *msg) {
    unsigned i, v;
    for (i = 0; i < 512u; i++) {
        if (!read_word(i, &v)) return 0;
        img[2u * i] = (unsigned char)v;
        img[2u * i + 1u] = (unsigned char)(v >> 8);
        if (cb && ((i & 31u) == 0u || i == 511u)) {
            int pct = p0 + (int)((i * (unsigned)(p1 - p0)) / 511u);
            cb(pct, msg);
        }
    }
    return 1;
}

static int read_block16(unsigned first_word, unsigned char out[16]) {
    unsigned i, v;
    for (i = 0; i < 8u; i++) {
        if (!read_word(first_word + i, &v)) return 0;
        out[2u * i] = (unsigned char)v;
        out[2u * i + 1u] = (unsigned char)(v >> 8);
    }
    return 1;
}

static int cfg_open(unsigned mode, unsigned sel, unsigned blocks) {
    unsigned char in[3] = { (unsigned char)mode, (unsigned char)sel, (unsigned char)blocks };
    return rpc_call(FU3_CONFIG_OPEN, in, 3, 5000) && !g_reply.refused &&
           g_reply.result && g_reply.out[0] == 0;
}

static int cfg_read(unsigned char out[16]) {
    if (!rpc_call(FU3_CONFIG_READ, NULL, 0, 5000) || g_reply.refused || !g_reply.result)
        return 0;
    memcpy(out, g_reply.out, 16);
    return 1;
}

static int cfg_write(const unsigned char blk[16]) {
    return rpc_call(FU3_CONFIG_WRITE, blk, 16, 5000) && !g_reply.refused &&
           g_reply.result && g_reply.out[0] == 0;
}

static int cfg_close(void) {
    int i;
    for (i = 0; i < 200; i++) {
        if (!rpc_call(FU3_CONFIG_CLOSE, NULL, 0, 5000)) return 0;
        if (g_reply.refused) return 0;
        if (g_reply.result && g_reply.out[0] == 0) return 1;
        if (!g_reply.result) return 0;
        pause_ms(1);
    }
    return 0;
}

static int frame_sum_ok(const unsigned char b[16]) {
    unsigned i, s = 0;
    for (i = 0; i < 15u; i++) s += b[i];
    return (s & 0xFFu) == b[15];
}

static int probe_usb_root(char *out_root, unsigned sz) {
    static const char *roots[2] = { "mass:/", "mass0:/" };
    char path[64];
    int i, fd;
    for (i = 0; i < 2; i++) {
        snprintf(path, sizeof(path), "%smecha_ok.tmp", roots[i]);
        fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (fd >= 0) {
            close(fd);
            remove(path);
            snprintf(out_root, sz, "%s", roots[i]);
            return 1;
        }
    }
    out_root[0] = '\0';
    return 0;
}

static int load_backup_file(const char *root, const char *name, unsigned char img[1024]) {
    char path[96];
    unsigned char extra;
    unsigned got = 0;
    int fd, n;
    snprintf(path, sizeof(path), "%s%s", root, name);
    fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    while (got < 1024u) {
        n = read(fd, img + got, (int)(1024u - got));
        if (n <= 0) break;
        got += (unsigned)n;
    }
    n = read(fd, &extra, 1);
    close(fd);
    return got == 1024u && n == 0;
}

static int write_backup_file(const char *root, const char *name, const unsigned char img[1024]) {
    static unsigned char rb[1024];
    char path[96];
    int fd, done = 0, n;
    snprintf(path, sizeof(path), "%s%s", root, name);
    fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) return 0;
    while (done < 1024) {
        n = write(fd, img + done, 1024 - done);
        if (n <= 0) break;
        done += n;
    }
    if (close(fd) < 0 || done != 1024) return 0;
    if (!load_backup_file(root, name, rb)) return 0;
    return memcmp(rb, img, 1024) == 0;
}

static unsigned nvm_serial_from_img(const unsigned char img[1024]) {
    return (unsigned)img[0x1F4] | ((unsigned)img[0x1F5] << 8) | ((unsigned)img[0x1F6] << 16);
}

static const char *mc_ver_tag(int supported) {
    if (supported == 12) return "5.00";
    if (supported == 11) return "5.02";
    if (supported == 10) return "5.04";
    if (supported == 9) return "5.06mx";
    if (supported == 8) return "5.06";
    if (supported == 7) return "5.12";
    if (supported == 6) return "6.04";
    if (supported == 5) return "6.02";
    if (supported == 4) return "6.00";
    if (supported == 3) return "6.06";
    if (supported == 2) return "6.12";
    if (supported == 1) return "6.10";
    return "unk";
}

static const unsigned char *mc_container_blob(int supported) {
    if (supported == 12) return install_container_500;
    if (supported == 11) return install_container_502;
    if (supported == 10) return install_container_504;
    if (supported == 9) return install_container_506mx;
    if (supported == 8) return install_container_506;
    if (supported == 7) return install_container_512;
    if (supported == 6) return install_container_604;
    if (supported == 5) return install_container_602;
    if (supported == 4) return install_container_600;
    if (supported == 3) return install_container_606;
    if (supported == 2) return install_container_612;
    return install_container;
}

static const unsigned char *mc_cleanlogo_container_blob(int supported) {
    if (supported == 3) return install_container_606_cleanlogo;
    if (supported == 2) return install_container_612_cleanlogo;
    if (supported == 1) return install_container_610_cleanlogo;
    return NULL;
}

static const unsigned char *mc_unlock_blob(int supported) {
    if (supported == 12) return unlock500_blob;
    if (supported == 11) return unlock502_blob;
    if (supported == 10) return unlock504_blob;
    if (supported == 9) return unlock506mx_blob;
    if (supported == 8) return unlock506_blob;
    if (supported == 7) return unlock512_blob;
    if (supported == 6) return unlock604_blob;
    if (supported == 5) return unlock602_blob;
    if (supported == 4) return unlock600_blob;
    if (supported == 3) return unlock606_blob;
    if (supported == 2) return unlock612_blob;
    return unlock610_blob;
}

/* 5.00..5.12 (BIOS 1.70/1.90) & 6.00..6.04 (BIOS 2.00E): auto-select 1.70 vs 1.90/2.00E window. */
static const unsigned char *mc_window_blob(const mecha_status_t *st, int skip_logo) {
    if (st->supported >= 4 && st->supported <= 12) {
        if (memcmp(st->bios_ver, "0170", 4) == 0) return install_window_170;
        return install_window_600;
    }
    return skip_logo ? install_window_skiplogo : install_window;
}

static void format_backup_name(int supported, unsigned serial, char *out, unsigned sz) {
    snprintf(out, sz, "nvm_backup_%s_%07u.bin", mc_ver_tag(supported), serial);
}

static int find_restore_backup(const mecha_status_t *st, char *found_name, unsigned sz) {
    static unsigned char tmp[1024];
    static const char *prefixes[4] = {
        "nvm_backup_288_%03u.bin",
        "nvm_backup_287_%03u.bin",
        "nvm_backup_286_%03u.bin",
        "nvm_backup_283_%03u.bin"
    };
    char cand[64];
    unsigned p, n;

    if (st->default_backup_name[0] &&
        load_backup_file(st->usb_root, st->default_backup_name, tmp) &&
        nvm_serial_from_img(tmp) == st->serial) {
        snprintf(found_name, sz, "%s", st->default_backup_name);
        return 1;
    }
    if (load_backup_file(st->usb_root, "nvm_backup_original.bin", tmp) &&
        nvm_serial_from_img(tmp) == st->serial) {
        snprintf(found_name, sz, "nvm_backup_original.bin");
        return 1;
    }
    for (p = 0; p < 4u; p++) {
        for (n = 0; n < 100u; n++) {
            snprintf(cand, sizeof(cand), prefixes[p], n);
            if (load_backup_file(st->usb_root, cand, tmp) &&
                nvm_serial_from_img(tmp) == st->serial) {
                snprintf(found_name, sz, "%s", cand);
                return 1;
            }
        }
    }
    found_name[0] = '\0';
    return 0;
}

void mecha_refresh_status(mecha_status_t *st) {
    unsigned char a = 0x00, b = 0xFD;
    unsigned char blk400[16], blk328[16];
    unsigned w250 = 0, w251 = 0;
    memset(st, 0, sizeof(*st));

    /* 0. BIOS version & region from rom0:ROMVER (e.g. "0220EC...") */
    {
        int rfd = open("rom0:ROMVER", O_RDONLY);
        if (rfd >= 0) {
            char rv[8];
            int rn = read(rfd, rv, 5);
            close(rfd);
            if (rn >= 4) {
                memcpy(st->bios_ver, rv, 4);
                st->bios_ver[4] = '\0';
            }
            if (rn >= 5) {
                st->bios_region = rv[4];
            }
        }
    }

    /* 1. MechaCon version, build date & console serial */
    if (rpc_call(FU3_SCMD, &a, 1, 3000) && g_reply.result) {
        st->rpc_ok = 1;
        st->ver_region = g_reply.out[0];
        st->ver_hi = g_reply.out[1];
        st->ver_lo = g_reply.out[2];
        if (rpc_call(FU3_SCMD, &b, 1, 3000) && g_reply.result && g_reply.out[0] == 0) {
            snprintf(st->date_str, sizeof(st->date_str), "20%02x-%02x-%02x %02x:%02x",
                     g_reply.out[1], g_reply.out[2], g_reply.out[3],
                     g_reply.out[4], g_reply.out[5]);
            if (st->ver_hi == 6 && (st->ver_lo & 0xFEu) == 10u &&
                memcmp(g_reply.out + 1, "\x06\x03\x29\x06\x48", 5) == 0) {
                st->supported = 1;  /* MechaCon 6.10 (SCPH-7700x) */
            } else if (st->ver_hi == 6 && (st->ver_lo & 0xFEu) == 12u &&
                       memcmp(g_reply.out + 1, "\x07\x01\x29\x03\x47", 5) == 0) {
                st->supported = 2;  /* MechaCon 6.12 (SCPH-9000x) */
            } else if (st->ver_hi == 6 && (st->ver_lo & 0xFEu) == 6u &&
                       memcmp(g_reply.out + 1, "\x05\x04\x27\x09\x17", 5) == 0) {
                st->supported = 3;  /* MechaCon 6.06 (SCPH-7500x) */
            } else if (((st->ver_hi == 6 && (st->ver_lo & 0xFEu) == 0u) ||
                        (st->ver_hi == 0 && st->ver_lo == 0)) &&
                       memcmp(g_reply.out + 1, "\x04\x06\x21\x09\x53", 5) == 0) {
                /* reported as 06.00 or 06.01 (or 00.00 on EEP_CS recovery boot) */
                st->supported = 4;  /* MechaCon 6.00/6.01 (SCPH-7000x, BIOS 2.00E) */
            } else if (st->ver_hi == 6 && (st->ver_lo & 0xFEu) == 2u &&
                       memcmp(g_reply.out + 1, "\x04\x07\x20\x09\x04", 5) == 0) {
                /* reported as 06.02 or 06.03, hence the 0xFE mask */
                st->supported = 5;  /* MechaCon 6.02/6.03 (SCPH-7000x, BIOS 2.00E) */
            } else if (st->ver_hi == 6 && (st->ver_lo & 0xFEu) == 4u &&
                       memcmp(g_reply.out + 1, "\x04\x12\x10\x01\x30", 5) == 0) {
                /* reported as 06.04 or 06.05, hence the 0xFE mask */
                st->supported = 6;  /* MechaCon 6.04/6.05 (SCPH-7000x, BIOS 2.00E) */
            } else if (st->ver_hi == 5 && (st->ver_lo & 0xFEu) == 12u &&
                       memcmp(g_reply.out + 1, "\x03\x11\x20\x20\x05", 5) == 0) {
                /* reported as 05.0c (5.12) or 05.0d (5.13), hence the 0xFE mask */
                st->supported = 7;  /* MechaCon 5.12/5.13 (SCPH-5000x, BIOS 1.90) */
            } else if (st->ver_hi == 5 && (st->ver_lo & 0xFEu) == 6u &&
                       memcmp(g_reply.out + 1, "\x03\x06\x25\x23\x03", 5) == 0) {
                /* reported as 05.06 or 05.07, hence the 0xFE mask */
                st->supported = 8;  /* MechaCon 5.06/5.07 (SCPH-5000x, BIOS 1.90) */
            } else if (st->ver_hi == 5 && (st->ver_lo & 0xFEu) == 6u &&
                       memcmp(g_reply.out + 1, "\x04\x04\x06\x13\x05", 5) == 0) {
                /* reported as 05.06 or 05.07, hence the 0xFE mask */
                st->supported = 9;  /* MechaCon 5.06MX (SCPH-5000x, BIOS 1.90) */
            } else if (st->ver_hi == 5 && (st->ver_lo & 0xFEu) == 4u &&
                       memcmp(g_reply.out + 1, "\x03\x04\x08\x23\x27", 5) == 0) {
                /* reported as 05.04 or 05.05, hence the 0xFE mask */
                st->supported = 10; /* MechaCon 5.04/5.05 (SCPH-5000x, BIOS 1.70/1.90) */
            } else if (st->ver_hi == 5 && (st->ver_lo & 0xFEu) == 2u &&
                       memcmp(g_reply.out + 1, "\x03\x03\x05\x22\x40", 5) == 0) {
                /* reported as 05.02 or 05.03, hence the 0xFE mask */
                st->supported = 11; /* MechaCon 5.02/5.03 (SCPH-5000x, BIOS 1.70/1.90) */
            } else if (st->ver_hi == 5 && (st->ver_lo & 0xFEu) == 0u &&
                       memcmp(g_reply.out + 1, "\x03\x01\x20\x15\x28", 5) == 0) {
                /* reported as 05.00 or 05.01, hence the 0xFE mask */
                st->supported = 12; /* MechaCon 5.00/5.01 (SCPH-50000, BIOS 1.70/1.90) */
            }
        }
        if (read_word(250u, &w250) && read_word(251u, &w251))
            st->serial = (w250 & 0xFFFFu) | ((w251 & 0xFFu) << 16);
        format_backup_name(st->supported, st->serial,
                           st->default_backup_name, sizeof(st->default_backup_name));

        /* Current console region: read NVM 192..195 (0x180..0x187) on Slim, else ROMVER */
        {
            const char *rname = NULL;
            if (st->ver_hi == 6) {
                unsigned char rp[8];
                unsigned w0 = 0, w1 = 0, w2 = 0, w3 = 0;
                if (read_word(192u, &w0) && read_word(193u, &w1) &&
                    read_word(194u, &w2) && read_word(195u, &w3)) {
                    rp[0] = (unsigned char)w0; rp[1] = (unsigned char)(w0 >> 8);
                    rp[2] = (unsigned char)w1; rp[3] = (unsigned char)(w1 >> 8);
                    rp[4] = (unsigned char)w2; rp[5] = (unsigned char)(w2 >> 8);
                    rp[6] = (unsigned char)w3; rp[7] = (unsigned char)(w3 >> 8);
                    if (memcmp(rp + 1, "Aeng", 4) == 0)      rname = "USA";
                    else if (memcmp(rp + 1, "Eeng", 4) == 0) rname = (rp[6] == 'O') ? "Oceania" : "Europe";
                    else if (memcmp(rp + 1, "Jjpn", 4) == 0) rname = "Japan";
                    else if (memcmp(rp + 1, "Heng", 4) == 0) rname = "Asia";
                    else if (memcmp(rp + 1, "Kkor", 4) == 0) rname = "Korea";
                    else if (memcmp(rp + 1, "Htch", 4) == 0) rname = "Taiwan";
                    else if (memcmp(rp + 1, "Reng", 4) == 0) rname = "Russia";
                    else if (memcmp(rp + 1, "Aspa", 4) == 0) rname = "Mexico";
                    else if (memcmp(rp + 1, "Csch", 4) == 0) rname = "China";
                }
            }
            if (!rname && st->bios_region != '\0') {
                unsigned r = st->ver_region & 7u;
                if (st->bios_region == 'A')      rname = (r == 7u) ? "Mexico" : "USA";
                else if (st->bios_region == 'E') rname = (r == 3u) ? "Oceania" : ((r == 5u) ? "Russia" : "Europe");
                else if (st->bios_region == 'J') rname = "Japan";
                else if (st->bios_region == 'H') rname = "Asia";
                else if (st->bios_region == 'C') rname = "China";
            }
            if (rname)
                snprintf(st->cur_region, sizeof(st->cur_region), "%s", rname);
        }
    }

    /* 2. USB & Backup presence */
    st->usb_ok = probe_usb_root(st->usb_root, sizeof(st->usb_root));
    if (st->usb_ok) {
        snprintf(g_usb_root, sizeof(g_usb_root), "%s", st->usb_root);
        st->has_backup = find_restore_backup(st, st->backup_name, sizeof(st->backup_name));
    }

    /* 3. Current NVM state (only label Stock when proven identical to factory container + zeroed latch) */
    if (st->rpc_ok && read_block16(400u, blk400) && read_block16(328u, blk328)) {
        static const unsigned char stock504_hdr[16] = {
            0xb1,0xea,0x8b,0xc0,0xc8,0x19,0x84,0x35,
            0x03,0xdc,0xcd,0x7d,0xd3,0x83,0xff,0x90
        };
        static const unsigned char stock512_hdr[16] = {
            0x93,0x85,0x9a,0xf5,0x2b,0x5b,0xd1,0xbd,
            0x03,0xdc,0xcd,0x7d,0xd3,0x83,0xff,0x90
        };
        static const unsigned char stock600_hdr[16] = {
            0x4d,0xa2,0x75,0x84,0x97,0x31,0x0b,0x48,
            0x03,0xdc,0xcd,0x7d,0xd3,0x83,0xff,0x90
        };
        static const unsigned char stock602_hdr[16] = {
            0xdb,0xc8,0x71,0x2d,0xa6,0x01,0x85,0x03,
            0x0f,0xbd,0x85,0x53,0x5f,0x34,0xe7,0x99
        };
        static const unsigned char stock604_hdr[16] = {
            0x67,0xc3,0x40,0x93,0xec,0x8a,0x9f,0x9c,
            0x03,0xdc,0xcd,0x7d,0xd3,0x83,0xff,0x90
        };
        static const unsigned char stock610_hdr[16] = {
            0x7e,0xac,0x5f,0xb3,0x78,0x19,0xa2,0x10,
            0x03,0xdc,0xcd,0x7d,0xd3,0x83,0xff,0x90
        };
        static const unsigned char stock612_hdr[16] = {
            0x03,0xdc,0xcd,0x7d,0xd3,0x83,0xff,0x90,
            0x03,0xdc,0xcd,0x7d,0xd3,0x83,0xff,0x90
        };
        static const unsigned char zero16[16] = {0};
        const unsigned char *want_c = mc_container_blob(st->supported);
        const unsigned char *want_cl = mc_cleanlogo_container_blob(st->supported);
        const unsigned char *want_u = mc_unlock_blob(st->supported);
        const unsigned char *want_s = (st->supported == 10) ? stock504_hdr :
                                      (st->supported == 7) ? stock512_hdr :
                                      (st->supported == 6) ? stock604_hdr :
                                      (st->supported == 5) ? stock602_hdr :
                                      (st->supported == 4) ? stock600_hdr :
                                      (st->supported == 1) ? stock610_hdr : stock612_hdr;
        if ((memcmp(blk400, want_c, 16) == 0 &&
             memcmp(blk328, install_latch328, 16) == 0) ||
            (want_cl != NULL &&
             memcmp(blk400, want_cl, 16) == 0 &&
             memcmp(blk328, install_l0l1_cleanlogo, 16) == 0) ||
            (st->supported == 4 &&
             memcmp(blk400, install_container_600_mc0boot, 16) == 0 &&
             memcmp(blk328, install_latch328, 16) == 0)) {
            st->state = MC_STATE_INSTALLED_288;
        } else if (memcmp(blk400, want_u, 16) == 0) {
            st->state = MC_STATE_UNLOCKED;
        } else if (st->supported &&
                   memcmp(blk400, want_s, 16) == 0 &&
                   memcmp(blk328, zero16, 16) == 0) {
            st->state = MC_STATE_STOCK;
        } else {
            st->state = MC_STATE_UNKNOWN;
        }
    }
}

static int ensure_backup_saved(const mecha_status_t *st, mecha_progress_cb cb,
                               char *saved_name, unsigned sz) {
    static unsigned char check[1024];
    char orig_name[64];
    unsigned ser;

    g_has_orig_backup = 0;
    if (!read_image(g_nvm_before, cb, 5, 25, "Reading full NVM (pass 1/2)..."))
        return 0;
    if (!read_image(check, cb, 25, 45, "Verifying NVM stability (pass 2/2)..."))
        return 0;
    if (memcmp(g_nvm_before, check, 1024) != 0)
        return 0;

    ser = nvm_serial_from_img(g_nvm_before);
    format_backup_name(st->supported, ser, orig_name, sizeof(orig_name));

    /* Only ever save the console's FIRST original backup (never create _00, _01, ... copies!) */
    if (load_backup_file(st->usb_root, orig_name, g_nvm_orig_backup)) {
        g_has_orig_backup = 1;
        if (cb) cb(50, "Original NVM backup verified on USB.");
        snprintf(saved_name, sz, "%s", orig_name);
        return 1;
    }

    if (cb) cb(50, "Writing verified 1024-byte backup to USB...");
    if (!write_backup_file(st->usb_root, orig_name, g_nvm_before))
        return 0;
    memcpy(g_nvm_orig_backup, g_nvm_before, 1024);
    g_has_orig_backup = 1;
    snprintf(saved_name, sz, "%s", orig_name);
    return 1;
}

static unsigned char g_mc_chunk[16384] __attribute__((aligned(64)));

static int install_fu3_elf_to_mc0(mecha_progress_cb cb, int *err_step, int *err_code) {
    int fd = -1, ret = -1;
    int mc_type = 0, mc_free = 0, mc_fmt = 0;
    unsigned off = 0;

    if (err_step) *err_step = 0;
    if (err_code) *err_code = 0;

    if (cb) cb(97, "Copying FU3.ELF to mc0:/FU3.ELF...");
    ret = mcInit(MC_TYPE_MC);
    if (ret < 0) ret = mcInit(MC_TYPE_XMC);
    if (ret < 0) {
        if (err_step) *err_step = 1;
        if (err_code) *err_code = ret;
        return 0;
    }

    /* Probe Slot 1 card so mcman initializes/refreshes card state */
    mcGetInfo(0, 0, &mc_type, &mc_free, &mc_fmt);
    mcSync(0, NULL, &ret);

    if (mcOpen(0, 0, "/FU3.ELF", MC_O_WRONLY | MC_O_CREAT | MC_O_TRUNC) < 0) {
        if (err_step) *err_step = 2;
        if (err_code) *err_code = -1;
        return 0;
    }
    mcSync(0, NULL, &fd);
    if (fd < 0) {
        if (err_step) *err_step = 3;
        if (err_code) *err_code = fd;
        return 0;
    }

    while (off < size_fu3_elf_blob) {
        unsigned chunk = size_fu3_elf_blob - off;
        if (chunk > sizeof(g_mc_chunk)) chunk = sizeof(g_mc_chunk);
        memcpy(g_mc_chunk, fu3_elf_blob + off, chunk);
        if (mcWrite(fd, g_mc_chunk, (int)chunk) < 0) {
            mcClose(fd);
            mcSync(0, NULL, &ret);
            if (err_step) *err_step = 4;
            if (err_code) *err_code = -1;
            return 0;
        }
        mcSync(0, NULL, &ret);
        if (ret != (int)chunk) {
            mcClose(fd);
            mcSync(0, NULL, &fd);
            if (err_step) *err_step = 5;
            if (err_code) *err_code = ret;
            return 0;
        }
        off += chunk;
    }
    mcClose(fd);
    mcSync(0, NULL, &ret);

    if (cb) cb(99, "Verifying mc0:/FU3.ELF...");
    if (mcOpen(0, 0, "/FU3.ELF", MC_O_RDONLY) < 0) {
        if (err_step) *err_step = 6;
        if (err_code) *err_code = -1;
        return 0;
    }
    mcSync(0, NULL, &fd);
    if (fd < 0) {
        if (err_step) *err_step = 7;
        if (err_code) *err_code = fd;
        return 0;
    }
    mcSeek(fd, 0, SEEK_END);
    mcSync(0, NULL, &ret);
    mcClose(fd);
    mcSync(0, NULL, &fd);
    if (ret != (int)size_fu3_elf_blob) {
        if (err_step) *err_step = 8;
        if (err_code) *err_code = ret;
        return 0;
    }
    return 1;
}

static int write_region(unsigned first, unsigned words, const unsigned char *img, unsigned off,
                        mecha_progress_cb cb, int p0, int p1, const char *msg) {
    unsigned i;
    for (i = 0; i < words; i++) {
        unsigned addr = first + i;
        unsigned want = img[2u * (off + i)] | ((unsigned)img[2u * (off + i) + 1u] << 8);
        unsigned have = 0;
        if (!read_word(addr, &have)) return 0;
        if (have != want) {
            if (!write_word(addr, want)) return 0;
            if (!read_word(addr, &have) || have != want) return 0;
        }
        if (cb && ((i & 7u) == 0u || i == words - 1u)) {
            int pct = p0 + (int)((i * (unsigned)(p1 - p0)) / (words > 1u ? words - 1u : 1u));
            cb(pct, msg);
        }
    }
    return 1;
}

static int verify_region(unsigned first, unsigned words, const unsigned char *img, unsigned off) {
    unsigned i, v;
    for (i = 0; i < words; i++) {
        unsigned want = img[2u * (off + i)] | ((unsigned)img[2u * (off + i) + 1u] << 8);
        if (!read_word(first + i, &v) || v != want) return 0;
    }
    return 1;
}

/* Mandatory Retail-DEX + Region NVM tables (exact MechaPwn values).
 * Order: USA (default), Europe, then remaining MechaPwn regions.
 * For Retail-DEX, region_params[0] = 0x41 ('A') and region_params[5] = 0x41 ('A')
 * on ALL regions so both PS2 and PS1 region checks are disabled (no RSOD on out-of-region discs).
 */
static const unsigned char g_region_keyseed[10] = {
    0x4d,0x65,0x63,0x68,0x61,0x50,0x77,0x6e,0x00,0xec /* "MechaPwn\0\xEC" */
};
static const unsigned char g_video_ntsc[16] = {
    0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40
};
static const unsigned char g_video_pal[16] = {
    0x40,0x00,0x00,0x00,0x00,0x10,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x50
};

static const unsigned char g_ct_usa_dex[10]     = {0x63,0xA8,0x35,0x2F,0xDA,0x53,0xB8,0x25,0x00,0x86}; /* 00130002 */
static const unsigned char g_ct_europe_dex[10]  = {0x1D,0xF2,0xB6,0x31,0x21,0xCE,0x9C,0x2F,0x00,0x4F}; /* 00130004 */
static const unsigned char g_ct_japan_dex[10]   = {0x8C,0x28,0x16,0x47,0x22,0x45,0x77,0x9C,0x00,0x74}; /* 00130001 */
static const unsigned char g_ct_asia_dex[10]    = {0xEE,0x92,0xCC,0x9E,0xEA,0x1A,0xA9,0x12,0x00,0x56}; /* 00130010 */
static const unsigned char g_ct_oceania_dex[10] = {0x9F,0x1F,0x8A,0x15,0x7D,0x7C,0x47,0xF8,0x00,0x6A}; /* 00130008 */
static const unsigned char g_ct_russia_dex[10]  = {0xA1,0x9D,0xC3,0x55,0x8A,0x71,0x4D,0xED,0x00,0x74}; /* 00130020 */
static const unsigned char g_ct_mexico_dex[10]  = {0x75,0xED,0x46,0x5D,0x9E,0xC9,0xD9,0x1E,0x00,0x9C}; /* 00130080 */
static const unsigned char g_ct_china_dex[10]   = {0x94,0x05,0x23,0xFE,0xB3,0xD1,0x9E,0x9B,0x00,0x88}; /* 00130040 */

typedef struct {
    const char *name;
    unsigned char params[12];
    const unsigned char *ct_dex;
    const unsigned char *video_cfg;
} mc_region_info_t;

static const mc_region_info_t g_regions[MC_REGION_COUNT] = {
    { "USA",     {0x41,0x41,0x65,0x6e,0x67,0x41,0x55,0x00,0x00,0x00,0x00,0x00}, g_ct_usa_dex,     g_video_ntsc }, /* AAengAU */
    { "Europe",  {0x41,0x45,0x65,0x6e,0x67,0x41,0x45,0x00,0x00,0x00,0x00,0x00}, g_ct_europe_dex,  g_video_pal  }, /* AEengAE */
    { "Japan",   {0x41,0x4a,0x6a,0x70,0x6e,0x41,0x4a,0x00,0x00,0x00,0x00,0x00}, g_ct_japan_dex,   g_video_ntsc }, /* AJjpnAJ */
    { "Asia",    {0x41,0x48,0x65,0x6e,0x67,0x41,0x41,0x00,0x00,0x00,0x00,0x00}, g_ct_asia_dex,    g_video_ntsc }, /* AHengAA */
    { "Oceania", {0x41,0x45,0x65,0x6e,0x67,0x41,0x4f,0x00,0x00,0x00,0x00,0x00}, g_ct_oceania_dex, g_video_pal  }, /* AEengAO */
    { "Korea",   {0x41,0x4b,0x6b,0x6f,0x72,0x41,0x41,0x00,0x00,0x00,0x00,0x00}, g_ct_asia_dex,    g_video_ntsc }, /* AKkorAA */
    { "Taiwan",  {0x41,0x48,0x74,0x63,0x68,0x41,0x41,0x00,0x00,0x00,0x00,0x00}, g_ct_asia_dex,    g_video_ntsc }, /* AHtchAA */
    { "Russia",  {0x41,0x52,0x65,0x6e,0x67,0x41,0x52,0x00,0x00,0x00,0x00,0x00}, g_ct_russia_dex,  g_video_pal  }, /* ARengAR */
    { "Mexico",  {0x41,0x41,0x73,0x70,0x61,0x41,0x4d,0x00,0x00,0x00,0x00,0x00}, g_ct_mexico_dex,  g_video_ntsc }, /* AAspaAM */
};

const char *mecha_region_name(int region_idx) {
    if (region_idx < 0 || region_idx >= MC_REGION_COUNT) return g_regions[0].name;
    return g_regions[region_idx].name;
}

/* On Deckard (6.06/6.10/6.12) use user-selected DEX ciphertext.
 * On non-Deckard (5.00..6.04) match rom0:ROMVER[4] + ver_region & 7 (exact MechaPwn logic). */
static const unsigned char *select_dex_ciphertext(const mecha_status_t *st, int region_idx) {
    int is_deckard = (st->ver_hi == 6 && st->ver_lo >= 6);
    if (!is_deckard && st->bios_region != '\0') {
        unsigned r = st->ver_region & 7u;
        if (st->bios_region == 'J') return g_ct_japan_dex;
        if (st->bios_region == 'C') return g_ct_china_dex;
        if (st->bios_region == 'E' && r == 3u) return g_ct_oceania_dex;
        if (st->bios_region == 'E' && r == 5u) return g_ct_russia_dex;
        if (st->bios_region == 'E') return g_ct_europe_dex;
        if (st->bios_region == 'A' && r == 7u) return g_ct_mexico_dex;
        if (st->bios_region == 'A') return g_ct_usa_dex;
        if (st->bios_region == 'H') return g_ct_asia_dex;
    }
    if (region_idx < 0 || region_idx >= MC_REGION_COUNT) region_idx = 0;
    return g_regions[region_idx].ct_dex;
}

static void restore_audit(void) {
    static const unsigned regions[8][2] = {
        {400u, 112u}, {328u, 16u}, {360u, 40u}, {256u, 24u},
        {280u, 32u},  {320u, 8u},  {192u, 6u},  {227u, 10u}
    };
    unsigned r, i;
    for (r = 0; r < 8u; r++) {
        for (i = 0; i < regions[r][1]; i++) {
            unsigned addr = regions[r][0] + i;
            unsigned want = g_nvm_before[2u * addr] | ((unsigned)g_nvm_before[2u * addr + 1u] << 8);
            unsigned have = 0;
            if (read_word(addr, &have) && have != want)
                write_word(addr, want);
        }
    }
}

int mecha_step1_backup_unlock(const mecha_status_t *st, mecha_progress_cb cb,
                              char *l1, unsigned l1_sz, char *l2, unsigned l2_sz) {
    static unsigned char cfg[INSTALL_UNLOCK_CONFIG_BLOCKS * 16u];
    static unsigned char cfgback[INSTALL_UNLOCK_CONFIG_BLOCKS * 16u];
    static unsigned char back[sizeof(unlock610_blob)];
    const unsigned char *ublob = mc_unlock_blob(st->supported);
    char bname[64];
    unsigned k, w;

    if (!st->supported) {
        snprintf(l1, l1_sz, "Unsupported MechaCon (%02x.%02x).", st->ver_hi, st->ver_lo);
        snprintf(l2, l2_sz, "Only MechaCon 5.00-5.12 & 6.00-6.12 are supported.");
        return 0;
    }
    if (!st->usb_ok) {
        snprintf(l1, l1_sz, "USB drive not detected.");
        snprintf(l2, l2_sz, "Insert a FAT32 USB drive for mandatory NVM backup.");
        return 0;
    }
    if (!ensure_backup_saved(st, cb, bname, sizeof(bname))) {
        snprintf(l1, l1_sz, "NVM Backup Gate FAILED (no writes performed).");
        snprintf(l2, l2_sz, "Check USB space/connection and retry.");
        return 0;
    }

    if (cb) cb(58, "Unlock Session 1/3: Reading config blocks 344..399...");
    if (!cfg_open(0u, 1u, INSTALL_UNLOCK_CONFIG_BLOCKS)) {
        snprintf(l1, l1_sz, "OpenConfig(read) failed.");
        snprintf(l2, l2_sz, "Backup %s is safe. No NVM changes made.", bname);
        return 0;
    }
    for (k = 0; k < INSTALL_UNLOCK_CONFIG_BLOCKS; k++) {
        if (!cfg_read(cfg + 16u * k)) {
            cfg_close();
            snprintf(l1, l1_sz, "ReadConfig failed on block %u.", k);
            snprintf(l2, l2_sz, "Stopped safely before any NVM write.");
            return 0;
        }
        /* MC0 Boot (FU3.ELF) uses OpenConfig(write,2) + WriteConfig(1 blk) for ram_call(0x02003C00),
         * leaving that 16-B packet in MechaCon RAM block 0 (NVM 344..351 itself is untouched!).
         * When NVM holds MC0 Boot window (360..399) and RAM block 0 is that exact ram_call packet,
         * normalize block 0 back to the true ReadNVM block 0 (g_nvm_before + 2*344). */
        if (k == 0u &&
            cfg[0] == 0x01u && (cfg[1] == 0x3Cu || cfg[1] == 0x3Bu) &&
            cfg[2] == 0x00u && cfg[3] == 0x02u &&
            cfg[4] == 0x00u && cfg[5] == 0x00u && cfg[6] == 0x00u && cfg[7] == 0x00u &&
            memcmp(g_nvm_before + 2u * 360u, install_window_600_mc0boot, 80u) == 0) {
            memcpy(cfg, g_nvm_before + 2u * 344u, 16u);
        }
        /* Clean Logo sender_entry patches B5+4 (block 5, byte 4) from 0x00 -> 0x40 in MechaCon RAM
         * during OSDCNF boot; normalize that single byte back to 0x00 when NVM holds Clean Logo B5. */
        if (k == 5u && cfg[5u * 16u + 4u] == 0x40u &&
            memcmp(g_nvm_before + 2u * 384u, install_window_cleanlogo + 48u, 16u) == 0) {
            cfg[5u * 16u + 4u] = 0x00u;
        }
        if (!frame_sum_ok(cfg + 16u * k)) {
            cfg_close();
            snprintf(l1, l1_sz, "ReadConfig checksum mismatch on block %u.", k);
            snprintf(l2, l2_sz, "Stopped safely before any NVM write.");
            return 0;
        }
    }
    if (memcmp(cfg, g_nvm_before + 2u * 344u, sizeof(cfg)) != 0) {
        cfg_close();
        snprintf(l1, l1_sz, "Cross-check failed (0x41 != 0x0A on 344..399).");
        snprintf(l2, l2_sz, "Stopped safely before any NVM write.");
        return 0;
    }
    if (!cfg_close()) {
        snprintf(l1, l1_sz, "CloseConfig(read) failed.");
        snprintf(l2, l2_sz, "Stopped safely before any NVM write.");
        return 0;
    }

    if (cb) cb(72, "Unlock Session 2/3: Writing WriteNVM unlock patch...");
    if (!cfg_open(1u, 1u, INSTALL_UNLOCK_BLOCKS)) {
        snprintf(l1, l1_sz, "OpenConfig(write 21) failed.");
        snprintf(l2, l2_sz, "No NVM changes made.");
        return 0;
    }
    for (k = 0; k < INSTALL_UNLOCK_CONFIG_BLOCKS; k++)
        if (!cfg_write(cfg + 16u * k)) { snprintf(l1, l1_sz, "WriteConfig(cfg) failed."); snprintf(l2, l2_sz, "Aborted."); return 0; }
    for (k = 0; k < INSTALL_UNLOCK_PATCH_BLOCKS; k++)
        if (!cfg_write(ublob + 16u * k)) { snprintf(l1, l1_sz, "WriteConfig(unlock) failed."); snprintf(l2, l2_sz, "Aborted."); return 0; }
    if (!cfg_close()) { snprintf(l1, l1_sz, "CloseConfig(session 2) failed."); snprintf(l2, l2_sz, "Aborted."); return 0; }

    if (cb) cb(86, "Unlock Session 3/3: Restoring config words 344..399...");
    if (!cfg_open(1u, 1u, INSTALL_UNLOCK_CONFIG_BLOCKS)) {
        snprintf(l1, l1_sz, "OpenConfig(restore cfg) failed.");
        snprintf(l2, l2_sz, "Aborted.");
        return 0;
    }
    for (k = 0; k < INSTALL_UNLOCK_CONFIG_BLOCKS; k++)
        if (!cfg_write(cfg + 16u * k)) { snprintf(l1, l1_sz, "WriteConfig(restore cfg) failed."); snprintf(l2, l2_sz, "Aborted."); return 0; }
    if (!cfg_close()) { snprintf(l1, l1_sz, "CloseConfig(session 3) failed."); snprintf(l2, l2_sz, "Aborted."); return 0; }

    if (cb) cb(94, "Verifying unlock patch & config readback...");
    for (w = 0; w < (unsigned)sizeof(back) / 2u; w++) {
        unsigned v;
        if (!read_word(400u + w, &v)) {
            snprintf(l1, l1_sz, "Readback failed at word %u.", 400u + w);
            snprintf(l2, l2_sz, "Do NOT install; check backup %s.", bname);
            return 0;
        }
        back[2u * w] = (unsigned char)v;
        back[2u * w + 1u] = (unsigned char)(v >> 8);
    }
    for (k = 0; k < INSTALL_UNLOCK_CONFIG_BLOCKS; k++) {
        if (!read_block16(344u + 8u * k, cfgback + 16u * k)) {
            snprintf(l1, l1_sz, "Config readback failed at block %u.", k);
            snprintf(l2, l2_sz, "Check backup %s.", bname);
            return 0;
        }
    }
    if (memcmp(back, ublob, sizeof(back)) != 0 || memcmp(cfgback, cfg, sizeof(cfg)) != 0) {
        snprintf(l1, l1_sz, "Unlock verify mismatch!");
        snprintf(l2, l2_sz, "Backup %s is safe on USB.", bname);
        return 0;
    }

    if (cb) cb(100, "Backup & Unlock Complete!");
    snprintf(l1, l1_sz, "Backup saved: %s (1024 B verified).", bname);
    snprintf(l2, l2_sz, "NOW UNPLUG AC POWER (COLD reboot), then run Step 2!");
    return 1;
}

int mecha_step2_install(const mecha_status_t *st, logo_mode_t logo_mode, int region_idx,
                        mecha_progress_cb cb,
                        char *l1, unsigned l1_sz, char *l2, unsigned l2_sz) {
    const unsigned char *cl_blob = (logo_mode == LOGO_MODE_CLEAN) ? mc_cleanlogo_container_blob(st->supported) : NULL;
    int clean_logo = (cl_blob != NULL);
    int mc0_boot = (logo_mode == LOGO_MODE_MC0_BOOT && st->supported == 4);
    int skip_logo = (logo_mode == LOGO_MODE_SKIP);
    const unsigned char *cblob = mc0_boot ? install_container_600_mc0boot :
                                 (clean_logo ? cl_blob : mc_container_blob(st->supported));
    const unsigned char *lblob = clean_logo ? install_l0l1_cleanlogo : install_latch328;
    const unsigned char *wblob = mc0_boot ? install_window_600_mc0boot :
                                 (clean_logo ? install_window_cleanlogo : mc_window_blob(st, skip_logo));
    const unsigned char *b10blob = clean_logo ? install_b10b13_cleanlogo : NULL;
    int is_slim = (st->ver_hi == 6);
    const mc_region_info_t *reg;
    const unsigned char *ct_dex;
    char bname[64];

    if (region_idx < 0 || region_idx >= MC_REGION_COUNT) region_idx = 0;
    reg = &g_regions[region_idx];
    ct_dex = select_dex_ciphertext(st, region_idx);

    if (!st->supported) {
        snprintf(l1, l1_sz, "Unsupported MechaCon (%02x.%02x).", st->ver_hi, st->ver_lo);
        snprintf(l2, l2_sz, "Only MechaCon 5.00-5.12 & 6.00-6.12 are supported.");
        return 0;
    }
    if (!st->usb_ok) {
        snprintf(l1, l1_sz, "USB drive not detected.");
        snprintf(l2, l2_sz, "Insert USB with your NVM backup before installing.");
        return 0;
    }
    if (!ensure_backup_saved(st, cb, bname, sizeof(bname))) {
        snprintf(l1, l1_sz, "NVM Backup Gate FAILED (no writes performed).");
        snprintf(l2, l2_sz, "Check USB drive and retry.");
        return 0;
    }

    if (!write_region(INSTALL_CONTAINER_FIRST, INSTALL_CONTAINER_WORDS, cblob, 0,
                      cb, 52, 66, "Writing Force Unlock V3 container (400..511)...")) {
        restore_audit();
        snprintf(l1, l1_sz, "WriteNVM failed on 400..511 (WriteNVM locked?).");
        snprintf(l2, l2_sz, "Run Step 1 (Backup + Unlock) + UNPLUG AC POWER first!");
        return 0;
    }
    if (!write_region(INSTALL_LATCH328_FIRST, INSTALL_LATCH328_WORDS, lblob, 0,
                      cb, 66, 71, clean_logo ? "Writing Clean Logo L0..L1 (328..343)..." :
                                               "Writing 32-B ReadKey latch (328..343)...")) {
        restore_audit();
        snprintf(l1, l1_sz, "Write failed on 328..343 (rolled back).");
        snprintf(l2, l2_sz, "Retry after COLD power cycle.");
        return 0;
    }
    if (!write_region(INSTALL_WINDOW_A1_FIRST, INSTALL_WINDOW_A1_WORDS, wblob, 0,
                      cb, 71, 77, "Writing window B2..B6 (360..399)...")) {
        restore_audit();
        snprintf(l1, l1_sz, "Write failed on 360..399 (rolled back).");
        snprintf(l2, l2_sz, "Retry after COLD power cycle.");
        return 0;
    }
    if (!write_region(INSTALL_WINDOW_B_FIRST, INSTALL_WINDOW_B_WORDS, wblob, 40u,
                      cb, 77, 82, "Writing window B7..B9 (256..279)...")) {
        restore_audit();
        snprintf(l1, l1_sz, "Write failed on 256..279 (rolled back).");
        snprintf(l2, l2_sz, "Retry after COLD power cycle.");
        return 0;
    }
    /* For any 384-B mode (MC0 Boot / Skip Logo / Stock Logo):
     * if NVM 280..311 (DVD-Video config) was previously overwritten by a 448-B Experimental build,
     * automatically restore the original 280..311 words from the console's primary USB backup! */
    int restore_dvd_280 = (b10blob == NULL && g_has_orig_backup &&
        memcmp(g_nvm_before + 2u * 280u, g_nvm_orig_backup + 2u * 280u, 64u) != 0);

    if (b10blob != NULL) {
        if (!write_region(280u, 32u, b10blob, 0,
                          cb, 82, 87, "Writing Clean Logo B10..B13 (280..311)...")) {
            restore_audit();
            snprintf(l1, l1_sz, "Write failed on 280..311 (rolled back).");
            snprintf(l2, l2_sz, "Retry after COLD power cycle.");
            return 0;
        }
    } else if (restore_dvd_280) {
        if (!write_region(280u, 32u, g_nvm_orig_backup + 2u * 280u, 0,
                          cb, 82, 87, "Restoring original DVD-Video config (280..311)...")) {
            restore_audit();
            snprintf(l1, l1_sz, "Write failed restoring DVD config 280..311 (rolled back).");
            snprintf(l2, l2_sz, "Retry after COLD power cycle.");
            return 0;
        }
    }
    if (is_slim) {
        if (!write_region(320u, 8u, reg->video_cfg, 0,
                          cb, 87, 89, "Writing PAL/NTSC video config (320..327)...")) {
            restore_audit();
            snprintf(l1, l1_sz, "Write failed on 320..327 (rolled back).");
            snprintf(l2, l2_sz, "Retry after COLD power cycle.");
            return 0;
        }
        if (!write_region(192u, 6u, reg->params, 0,
                          cb, 89, 91, "Writing Retail-DEX region params (192..197)...")) {
            restore_audit();
            snprintf(l1, l1_sz, "Write failed on 192..197 (rolled back).");
            snprintf(l2, l2_sz, "Retry after COLD power cycle.");
            return 0;
        }
    }
    if (!write_region(227u, 5u, g_region_keyseed, 0,
                      cb, 91, 93, "Writing Retail-DEX keyseed (227..231)...") ||
        !write_region(232u, 5u, ct_dex, 0,
                      cb, 93, 95, "Writing Retail-DEX region block (232..236)...")) {
        restore_audit();
        snprintf(l1, l1_sz, "Write failed on Retail-DEX 227..236 (rolled back).");
        snprintf(l2, l2_sz, "Retry after COLD power cycle.");
        return 0;
    }

    if (cb) cb(96, "Verifying all NVM regions & Retail-DEX...");
    if (!verify_region(INSTALL_CONTAINER_FIRST, INSTALL_CONTAINER_WORDS, cblob, 0) ||
        !verify_region(INSTALL_LATCH328_FIRST, INSTALL_LATCH328_WORDS, lblob, 0) ||
        !verify_region(INSTALL_WINDOW_A1_FIRST, INSTALL_WINDOW_A1_WORDS, wblob, 0) ||
        !verify_region(INSTALL_WINDOW_B_FIRST, INSTALL_WINDOW_B_WORDS, wblob, 40u) ||
        (b10blob != NULL && !verify_region(280u, 32u, b10blob, 0)) ||
        (restore_dvd_280 && !verify_region(280u, 32u, g_nvm_orig_backup + 2u * 280u, 0)) ||
        (is_slim && !verify_region(320u, 8u, reg->video_cfg, 0)) ||
        (is_slim && !verify_region(192u, 6u, reg->params, 0)) ||
        !verify_region(227u, 5u, g_region_keyseed, 0) ||
        !verify_region(232u, 5u, ct_dex, 0)) {
        restore_audit();
        snprintf(l1, l1_sz, "Final readback verification failed (rolled back).");
        snprintf(l2, l2_sz, "Your backup %s is safe on USB.", bname);
        return 0;
    }

    if (mc0_boot) {
        int mc_step = 0, mc_err = 0;
        int mc_ok = install_fu3_elf_to_mc0(cb, &mc_step, &mc_err);
        if (cb) cb(100, mc_ok ? "MC0 Boot NVM + mc0:/FU3.ELF Installed!"
                              : "MC0 Boot NVM Installed (no MC0 found)!");
        if (mc_ok) {
            snprintf(l1, l1_sz, "Retail-DEX (%s) + MC0 Boot + mc0:/FU3.ELF OK!", reg->name);
            snprintf(l2, l2_sz, "UNPLUG AC POWER (COLD reboot) to activate!");
        } else {
            snprintf(l1, l1_sz, "NVM (%s) OK, mc0:/FU3.ELF err s=%d r=%d.", reg->name, mc_step, mc_err);
            snprintf(l2, l2_sz, "Insert MC in Slot 1 & re-run Step 2, or copy FU3.ELF manually.");
        }
        return 1;
    }

    if (cb) cb(100, "Force Unlock V3 + Retail-DEX Installed!");
    snprintf(l1, l1_sz, "Retail-DEX (%s) + %s verified.",
             reg->name,
             clean_logo ? "Clean PS2LOGO (448 B)" :
             (skip_logo ? "Skip Logo ON (384 B)" : "Skip Logo OFF (384 B)"));
    snprintf(l2, l2_sz, "UNPLUG AC POWER (COLD reboot) to activate Force Unlock V3!");
    return 1;
}

int mecha_step3_restore(const mecha_status_t *st, mecha_progress_cb cb,
                        char *l1, unsigned l1_sz, char *l2, unsigned l2_sz) {
    static unsigned char img[1024];
    char bname[64];

    if (!st->supported) {
        snprintf(l1, l1_sz, "Unsupported MechaCon (%02x.%02x).", st->ver_hi, st->ver_lo);
        snprintf(l2, l2_sz, "Only MechaCon 5.00-5.12 & 6.00-6.12 are supported.");
        return 0;
    }
    if (!st->usb_ok || !find_restore_backup(st, bname, sizeof(bname))) {
        snprintf(l1, l1_sz, "No matching NVM backup found on USB.");
        snprintf(l2, l2_sz, "Place %s (1024 B) on USB root.", st->default_backup_name);
        return 0;
    }
    if (cb) cb(10, "Loading original NVM backup from USB...");
    if (!load_backup_file(st->usb_root, bname, img)) {
        snprintf(l1, l1_sz, "Failed to read %s (must be 1024 B).", bname);
        snprintf(l2, l2_sz, "Check USB drive and retry.");
        return 0;
    }
    if (nvm_serial_from_img(img) != st->serial) {
        snprintf(l1, l1_sz, "Backup serial mismatch (%07u != %07u).",
                 nvm_serial_from_img(img), st->serial);
        snprintf(l2, l2_sz, "Refusing to flash another console's NVM backup!");
        return 0;
    }

    if (!write_region(400u, 112u, img, 400u, cb, 15, 50, "Restoring container words 400..511...")) {
        snprintf(l1, l1_sz, "WriteNVM failed on 400..511 (WriteNVM locked?).");
        snprintf(l2, l2_sz, "Run Step 1 (Unlock) + UNPLUG AC POWER first, then Restore!");
        return 0;
    }
    if (!write_region(256u, 144u, img, 256u, cb, 50, 84, "Restoring OSD & config words 256..399...")) {
        snprintf(l1, l1_sz, "Restore write failed on 256..399.");
        snprintf(l2, l2_sz, "Retry after COLD power cycle.");
        return 0;
    }
    if (!write_region(192u, 6u, img, 192u, cb, 84, 89, "Restoring original region params (192..197)...") ||
        !write_region(227u, 10u, img, 227u, cb, 89, 94, "Restoring original CEX/region (227..236)...")) {
        snprintf(l1, l1_sz, "Restore write failed on region/CEX words.");
        snprintf(l2, l2_sz, "Retry after COLD power cycle.");
        return 0;
    }

    if (cb) cb(96, "Verifying restored NVM (CEX/region + 256..511)...");
    if (!verify_region(400u, 112u, img, 400u) ||
        !verify_region(256u, 144u, img, 256u) ||
        !verify_region(192u, 6u, img, 192u) ||
        !verify_region(227u, 10u, img, 227u)) {
        snprintf(l1, l1_sz, "Restore verification mismatch!");
        snprintf(l2, l2_sz, "Retry Restore before powering off.");
        return 0;
    }

    if (cb) cb(100, "Original NVM Restored!");
    snprintf(l1, l1_sz, "Restored CEX/region + 256..511 from %s.", bname);
    snprintf(l2, l2_sz, "UNPLUG AC POWER (COLD reboot) to return to original NVM!");
    return 1;
}
