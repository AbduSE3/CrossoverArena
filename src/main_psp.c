/* PSP entry point: callbacks, controller, audio thread, main loop. */
#include <pspkernel.h>
#include <pspctrl.h>
#include <pspaudiolib.h>
#include <psppower.h>
#include <string.h>
#include <stdio.h>
#include "plat.h"

PSP_MODULE_INFO("CrossoverArena", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

static volatile int exitRequest = 0;

static int exit_cb(int a, int b, void *c) { exitRequest = 1; return 0; }
static int cb_thread(SceSize args, void *argp) {
    int cbid = sceKernelCreateCallback("Exit Callback", exit_cb, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}
static void setup_callbacks(void) {
    int thid = sceKernelCreateThread("update_thread", cb_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);
}

static void audio_cb(void *buf, unsigned int length, void *userdata) {
    mix_render((short *)buf, (int)length);
}

int main(int argc, char *argv[]) {
    setup_callbacks();
    scePowerSetClockFrequency(333, 333, 166);

    /* directory of EBOOT.PBP, e.g. "ms0:/PSP/GAME/CrossoverArena/" */
    char base[256] = "";
    if (argc > 0 && argv[0]) {
        strncpy(base, argv[0], sizeof base - 1);
        char *slash = strrchr(base, '/');
        if (slash) slash[1] = 0; else base[0] = 0;
    }

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    gfx_init();
    mix_init(base);
    pspAudioInit();
    pspAudioSetChannelCallback(0, audio_cb, NULL);
    game_init(base);

    Pad pad; memset(&pad, 0, sizeof pad);
    unsigned prev = 0;
    while (!exitRequest && !game_quit_requested()) {
        SceCtrlData c;
        sceCtrlReadBufferPositive(&c, 1);
        pad.held = c.Buttons;
        pad.pressed = c.Buttons & ~prev;
        pad.released = prev & ~c.Buttons;
        prev = c.Buttons;
        pad.ax = (c.Lx - 128) / 127.0f;
        pad.ay = (c.Ly - 128) / 127.0f;
        game_frame(&pad, 1.0f / 60.0f);
    }
    pspAudioEnd();
    sceKernelExitGame();
    return 0;
}
