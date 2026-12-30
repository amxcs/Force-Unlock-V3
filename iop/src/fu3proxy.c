#include "irx_imports.h"
#include "../../src/protocol.h"

IRX_ID("fu3proxy", 1, 0);
extern struct irx_export_table _exp_fu3proxy;

static SifRpcDataQueue_t queue;
static SifRpcServerData_t server;
static unsigned char rpcbuf[256] __attribute__((aligned(64)));

static int nvm_word(const unsigned char *in) {
    return (in[0] << 8) | in[1];
}

/* Strict SCMD allowlist for Force Unlock V3:
 *   FU3_SCMD         sceCdApplySCmd(0x03, 1 B)  -> 0x03/0x00 version, 0x03/0xFD date
 *   FU3_READ         sceCdApplySCmd(0x0A, 2 B)  -> SCMD 0x0A ReadNVM (word read)
 *   FU3_WRITE        sceCdApplySCmd(0x0B, 4 B)  -> SCMD 0x0B WriteNVM (word write)
 *   FU3_CONFIG_OPEN  sceCdApplySCmd(0x40, 3 B)  -> SCMD 0x40 OpenConfig
 *   FU3_CONFIG_READ  sceCdApplySCmd(0x41, 0 B)  -> SCMD 0x41 ReadConfig (16 raw bytes)
 *   FU3_CONFIG_WRITE sceCdApplySCmd(0x42,16 B)  -> SCMD 0x42 WriteConfig
 *   FU3_CONFIG_CLOSE sceCdApplySCmd(0x43, 0 B)  -> SCMD 0x43 CloseConfig
 */
static void *request(int fn, void *buf, int len) {
    fu3_rpc_t *p = buf;
    if (!p || len != (int)sizeof(*p)) return buf;
    p->magic = FU3_MAGIC;
    p->result = 0;
    p->refused = 0;
    p->timeout = 0;
    p->polls = 0;
    switch (fn) {
    case FU3_STATUS:
        p->result = 1;
        break;
    case FU3_SCMD:
        if (p->length == 1 && (p->in[0] == 0x00 || p->in[0] == 0xfd)) {
            memset(p->out, 0xcc, sizeof(p->out));
            p->result = sceCdApplySCmd(3, p->in, 1, p->out);
        } else {
            p->refused = FU3_BAD_REQUEST;
        }
        break;
    case FU3_READ:
        if (p->length != 2 || nvm_word(p->in) >= 512) {
            p->refused = FU3_BAD_REQUEST;
            break;
        }
        memset(p->out, 0xcc, sizeof(p->out));
        p->result = sceCdApplySCmd(0x0a, p->in, 2, p->out);
        break;
    case FU3_WRITE:
        if (p->length != 4 || nvm_word(p->in) >= 512) {
            p->refused = FU3_BAD_REQUEST;
            break;
        }
        memset(p->out, 0xcc, sizeof(p->out));
        p->result = sceCdApplySCmd(0x0b, p->in, 4, p->out);
        break;
    case FU3_CONFIG_OPEN:
        if (p->length != 3 || p->in[0] > 1u || p->in[1] > 2u) {
            p->refused = FU3_BAD_REQUEST;
            break;
        }
        memset(p->out, 0xcc, sizeof(p->out));
        p->result = sceCdApplySCmd(0x40, p->in, 3, p->out);
        break;
    case FU3_CONFIG_READ:
        if (p->length != 0) {
            p->refused = FU3_BAD_REQUEST;
            break;
        }
        memset(p->out, 0xcc, sizeof(p->out));
        p->result = sceCdApplySCmd(0x41, p->in, 0, p->out);
        break;
    case FU3_CONFIG_WRITE:
        if (p->length != 16) {
            p->refused = FU3_BAD_REQUEST;
            break;
        }
        memset(p->out, 0xcc, sizeof(p->out));
        p->result = sceCdApplySCmd(0x42, p->in, 16, p->out);
        break;
    case FU3_CONFIG_CLOSE:
        if (p->length != 0) {
            p->refused = FU3_BAD_REQUEST;
            break;
        }
        memset(p->out, 0xcc, sizeof(p->out));
        p->result = sceCdApplySCmd(0x43, p->in, 0, p->out);
        break;
    default:
        p->refused = FU3_BAD_REQUEST;
        break;
    }
    p->error = sceCdGetError();
    p->type = sceCdGetDiskType();
    p->ready = sceCdDiskReady(1);
    p->status = sceCdStatus();
    return buf;
}

static void worker(void *unused) {
    (void)unused;
    if (!sceSifCheckInit()) sceSifInit();
    sceSifInitRpc(0);
    sceSifSetRpcQueue(&queue, GetThreadId());
    sceSifRegisterRpc(&server, FU3_RPC, request, rpcbuf, 0, 0, &queue);
    sceSifRpcLoop(&queue);
}

int _start(int argc, char **argv) {
    iop_thread_t t = {0};
    int id;
    (void)argc;
    (void)argv;
    if (RegisterLibraryEntries(&_exp_fu3proxy)) return MODULE_NO_RESIDENT_END;
    t.attr = TH_C;
    t.priority = 0x28;
    t.stacksize = 0x1000;
    t.thread = worker;
    id = CreateThread(&t);
    if (id < 0 || StartThread(id, 0) < 0) return MODULE_NO_RESIDENT_END;
    return MODULE_RESIDENT_END;
}
