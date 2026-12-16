/* bench_grid on the Wii. See bench_grid.c.
 *
 * Every line goes to OSREPORT (what a headless Dolphin run collects), to the TV through libogc's
 * text console, and to sd:/apps/geomgrid/bench.txt when the card is readable. The file is
 * rewritten on each run and flushed after every line.
 *
 * Started from a loader such as the Homebrew Channel (argv[0] has a device name, like
 * "sd:/apps/geomgrid/boot.dol"), the program waits for HOME on any Wii Remote or for RESET before
 * it exits, so the result stays on screen. Under Dolphin there are no arguments and it exits at
 * once, which is what scripts/run_wii.sh relies on.
 *
 * Under Dolphin the time base advances with Dolphin's count of emulated cycles, which doesn't
 * model Broadway's caches or its pipeline, so those figures say little about a real Wii. */
#include <gccore.h>
#include <ogc/lwp_watchdog.h>
#include <fat.h>
#include <wiiuse/wpad.h>

#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "geom/geom.h"
#include "../bench_grid.h"

static FILE* logfile;
static volatile bool reset_pressed;

static uint64_t now_ns(void) { return (uint64_t)ticks_to_nanosecs(gettime()); }

static void on_reset(u32 irq, void* ctx) {
  (void)irq;
  (void)ctx;
  reset_pressed = true;
}

static void emit(const char* line) {
  SYS_Report("%s", line);
  fputs(line, stdout);
  if (logfile) {
    fputs(line, logfile);
    fflush(logfile);
  }
}

static void emitf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
static void emitf(const char* fmt, ...) {
  char line[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(line, sizeof line, fmt, ap);
  va_end(ap);
  emit(line);
}

static void* init_console(void) {
  VIDEO_Init();
  GXRModeObj* mode = VIDEO_GetPreferredMode(NULL);
  void* fb = MEM_K0_TO_K1(SYS_AllocateFramebuffer(mode));
  VIDEO_Configure(mode);
  VIDEO_SetNextFramebuffer(fb);
  VIDEO_SetBlack(false);
  VIDEO_Flush();
  VIDEO_WaitVSync();
  if (mode->viTVMode & VI_NON_INTERLACE) VIDEO_WaitVSync();
  CON_Init(fb, 20, 20, mode->fbWidth - 40, mode->xfbHeight - 40, mode->fbWidth * VI_DISPLAY_PIX_SZ);
  /* the console starts below row 2 of the 20-pixel margin; this puts the cursor at its top */
  printf("\x1b[2;0H");
  return fb;
}

int main(int argc, char** argv) {
  SYS_STDIO_Report(false);
  __asm__ volatile("mtfsb0 29");
  init_console();
  SYS_SetResetCallback(on_reset);

  bool from_loader = argc > 0 && argv && argv[0] && strchr(argv[0], ':') != NULL;

  if (fatInitDefault()) {
    mkdir("sd:/apps", 0777);
    mkdir("sd:/apps/geomgrid", 0777);
    logfile = fopen("sd:/apps/geomgrid/bench.txt", "w");
  }

  emitf("geom %s grid benchmark\n", GEOM_VERSION);
  time_t t = time(NULL);
  struct tm* tm = t > 0 ? gmtime(&t) : NULL;
  if (tm) {
    char stamp[48];
    strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S UTC", tm);
    emitf("%s\n", stamp);
  }
  if (!logfile) emit("no bench.txt: the SD card isn't readable here\n");
  emit("\nRunning, this takes a few seconds...\n\n");

  geom_bench_set_output(emit);
  int rc = geom_bench_grid(20000u, 5, now_ns);
  emitf("\nbench_grid wii: finished with %d\n", rc);

  if (logfile) fclose(logfile);

  if (from_loader) {
    emit("\nPress HOME on a Wii Remote, or RESET, to exit.\n");
    WPAD_Init();
    while (!reset_pressed) {
      WPAD_ScanPads();
      bool home = false;
      for (int i = 0; i < 4; i++)
        if (WPAD_ButtonsDown(i) & WPAD_BUTTON_HOME) home = true;
      if (home) break;
      VIDEO_WaitVSync();
    }
  }
  fflush(stdout);
  exit(rc);
}
