#include <iopcontrol.h>
#include <iopheap.h>
#include <kernel.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <sifrpc.h>
#include <stdio.h>
#include <tamtypes.h>

#include "mecha_ops.h"
#include "pad.h"
#include "ui.h"

extern unsigned char sio2man_irx[], padman_irx[], mcman_irx[], mcserv_irx[],
                     iomanX_irx[], fileXio_irx[], usbd_irx[], usbhdfsd_irx[], fu3proxy_irx[];
extern unsigned int size_sio2man_irx, size_padman_irx, size_mcman_irx, size_mcserv_irx,
                    size_iomanX_irx, size_fileXio_irx, size_usbd_irx, size_usbhdfsd_irx, size_fu3proxy_irx;

static int load_irx(void *data, unsigned int size) {
    int ret = 0;
    int id = SifExecModuleBuffer(data, size, 0, NULL, &ret);
    if (id < 0 || ret != 0) return -1;
    return 0;
}

int main(void) {
    SifInitRpc(0);
    while (!SifIopReset("", 0)) {}
    while (!SifIopSync()) {}

    SifInitRpc(0);
    SifInitIopHeap();
    SifLoadFileInit();
    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();
    sbv_patch_fileio();

    load_irx(sio2man_irx, size_sio2man_irx);
    load_irx(padman_irx, size_padman_irx);
    load_irx(mcman_irx, size_mcman_irx);
    load_irx(mcserv_irx, size_mcserv_irx);
    load_irx(iomanX_irx, size_iomanX_irx);
    load_irx(fileXio_irx, size_fileXio_irx);
    load_irx(usbd_irx, size_usbd_irx);
    load_irx(usbhdfsd_irx, size_usbhdfsd_irx);
    load_irx(fu3proxy_irx, size_fu3proxy_irx);

    mecha_rpc_init();
    PadInitPads();

    if (ui_init() == 0) {
        ui_run();
        ui_shutdown();
    }

    PadDeinitPads();
    SifLoadFileExit();
    SifExitIopHeap();
    SifExitRpc();

    LoadExecPS2("rom0:OSDSYS", 0, NULL);

    for (;;) SleepThread();
    return 0;
}
