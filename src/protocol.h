#ifndef FU3_PROTOCOL_H
#define FU3_PROTOCOL_H
/* Force Unlock V3 -- EE <-> IOP RPC protocol.
 *
 * Strict SCMD allowlist:
 *   0x03  (0x00 version / 0xFD date)        FU3_SCMD
 *   0x0A  ReadNVM (word)                    FU3_READ
 *   0x0B  WriteNVM (word)                   FU3_WRITE
 *   0x40  OpenConfig                        FU3_CONFIG_OPEN
 *   0x41  ReadConfig (16 raw bytes)         FU3_CONFIG_READ
 *   0x42  WriteConfig (16 B)                FU3_CONFIG_WRITE
 *   0x43  CloseConfig                       FU3_CONFIG_CLOSE
 */
#define FU3_RPC   0x80001420
#define FU3_MAGIC 0x33554650 /* PFU3 */

enum {
    FU3_STATUS = 0,
    FU3_SCMD = 1,
    FU3_READ = 2,
    FU3_WRITE = 3,
    FU3_CONFIG_OPEN = 16,
    FU3_CONFIG_WRITE = 17,
    FU3_CONFIG_CLOSE = 18,
    FU3_CONFIG_READ = 19
};

enum {
    FU3_OK = 0,
    FU3_BAD_REQUEST = 1,
    FU3_NOT_READY = 2
};

typedef struct {
    unsigned magic;
    int result, error, type, status, ready;
    unsigned polls, busy;
    unsigned char length, refused, timeout, reserved;
    unsigned char in[16];
    unsigned char out[160];
    unsigned guard0, guard1;
    unsigned char response_len, guard_ok, pad[2];
} fu3_rpc_t;

typedef char fu3_rpc_size[(sizeof(fu3_rpc_t) == 224) ? 1 : -1];
#endif
