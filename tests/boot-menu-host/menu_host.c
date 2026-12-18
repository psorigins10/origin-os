/*
 * ORIXIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIXIN OS Contributors
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Host-side test rig for bootloader/src/boot/boot_menu.c: fake UEFI
 * firmware, fake GOP framebuffer, fake clock, scripted keys. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <boot/boot_menu.h>
#include <boot/boot_action.h>
#include <boot/boot_discovery.h>

static unsigned long long gNow = 0;                 /* fake clock, us */
unsigned long long UiHostNowUs(void) { return gNow; }

/* ---- framebuffer ---- */
static unsigned W = 1920, H = 1080, Fmt = 1;
static unsigned *Fb, *Prev;
static EFI_GRAPHICS_OUTPUT_MODE_INFORMATION GInfo;
static EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE GMode;
static EFI_GRAPHICS_OUTPUT_PROTOCOL Gop;

/* ---- script ---- */
typedef struct { unsigned long long T; unsigned short Scan; unsigned short Ch; } KEY;
static KEY Keys[64]; static int KeyCount = 0, KeyPos = 0;
typedef struct { unsigned long long T; char Name[64]; int Done; } SHOT;
static SHOT Shots[32]; static int ShotCount = 0;

static const char *OutDir = "out";
#define INIT_OUT() do { if (getenv("OUT")) OutDir = getenv("OUT"); } while (0)
static unsigned long long FrameCount = 0, WorstChanged = 0;
static unsigned long long SumChanged = 0, NavFrames = 0, NavStart = 0, NavEnd = 0;
static double MaxFrameMs = 0, SumFrameMs = 0; static unsigned long long TimedFrames = 0;
static struct timespec LastTs;

static void Dump(const char *Name)
{
    char P[256]; snprintf(P, sizeof P, "%s/%s.ppm", OutDir, Name);
    FILE *F = fopen(P, "wb"); fprintf(F, "P6\n%u %u\n255\n", W, H);
    for (unsigned i = 0; i < W * H; i++) {
        unsigned p = Fb[i]; unsigned r, g, b;
        if (Fmt == 1) { r = (p >> 16) & 255; g = (p >> 8) & 255; b = p & 255; }
        else          { r = p & 255; g = (p >> 8) & 255; b = (p >> 16) & 255; }
        fputc(r, F); fputc(g, F); fputc(b, F);
    }
    fclose(F);
}

static unsigned long long CountChanged(void)
{
    unsigned long long n = 0;
    for (unsigned i = 0; i < W * H; i++) if (Fb[i] != Prev[i]) n++;
    memcpy(Prev, Fb, (size_t)W * H * 4);
    return n;
}

static void FrameBoundary(int Animating)
{
    struct timespec Ts; clock_gettime(CLOCK_MONOTONIC, &Ts);
    if (LastTs.tv_sec || LastTs.tv_nsec) {
        double ms = (Ts.tv_sec - LastTs.tv_sec) * 1e3 + (Ts.tv_nsec - LastTs.tv_nsec) / 1e6;
        if (ms > MaxFrameMs) { MaxFrameMs = ms; } SumFrameMs += ms; TimedFrames++;
    }
    unsigned long long c = CountChanged();
    if (gNow >= NavStart && gNow < NavEnd) { SumChanged += c; NavFrames++; if (c > WorstChanged) WorstChanged = c; }
    FrameCount++; (void)Animating;
    for (int i = 0; i < ShotCount; i++)
        if (!Shots[i].Done && gNow >= Shots[i].T) { Dump(Shots[i].Name); Shots[i].Done = 1; }
}

/* ---- firmware stubs ---- */
static EFI_STATUS Alloc(EFI_MEMORY_TYPE T, UINTN S, VOID **P) { (void)T; *P = malloc(S); return *P ? EFI_SUCCESS : (EFI_STATUS)0x8000000000000009ULL; }
static EFI_STATUS Free(VOID *P) { free(P); return EFI_SUCCESS; }
static EFI_STATUS StallFn(UINTN us) { gNow += us; return EFI_SUCCESS; }
static EFI_STATUS CreateEv(UINT32 T, EFI_TPL N, EFI_EVENT_NOTIFY F, VOID *C, EFI_EVENT *E) { (void)T;(void)N;(void)F;(void)C; *E = (EFI_EVENT)malloc(8); return EFI_SUCCESS; }
static EFI_STATUS SetTimerFn(EFI_EVENT E, EFI_TIMER_DELAY T, UINT64 X) { (void)E;(void)T;(void)X; return EFI_SUCCESS; }
static EFI_STATUS CloseEv(EFI_EVENT E) { free(E); return EFI_SUCCESS; }
static EFI_EVENT KeyEv, PaceEv;

static EFI_STATUS WaitEv(UINTN N, EFI_EVENT *Ev, UINTN *Idx)
{
    int HasPace = 0;
    for (UINTN i = 0; i < N; i++) if (Ev[i] != KeyEv) HasPace = 1;
    FrameBoundary(HasPace);
    if (HasPace) { gNow += 16667; }
    else {                       /* idle: jump to the next key (or shot) */
        unsigned long long Next = ~0ULL;
        if (KeyPos < KeyCount) Next = Keys[KeyPos].T;
        for (int i = 0; i < ShotCount; i++) if (!Shots[i].Done && Shots[i].T < Next) Next = Shots[i].T;
        if (Next == ~0ULL) { fprintf(stderr, "deadlock: idle with nothing scheduled\n"); exit(2); }
        if (Next > gNow) gNow = Next;
    }
    *Idx = 0;
    clock_gettime(CLOCK_MONOTONIC, &LastTs);
    return EFI_SUCCESS;
}

static EFI_STATUS ReadKey(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *T, EFI_INPUT_KEY *K)
{
    (void)T;
    if (KeyPos < KeyCount && Keys[KeyPos].T <= gNow) {
        K->ScanCode = Keys[KeyPos].Scan; K->UnicodeChar = Keys[KeyPos].Ch; KeyPos++; return EFI_SUCCESS;
    }
    return EFI_NOT_READY;
}

EFI_STATUS BootDiscoveryScan(EFI_SYSTEM_TABLE *S, BOOT_MENU *M)
{
    (void)S;
    static const char *Extra[] = { 0 };
    (void)Extra;
    extern int gExtraEntries;
    for (int i = 0; i < gExtraEntries; i++) {
        BOOT_MENU_ENTRY *E = &M->Entries[M->Count];
        memset(E, 0, sizeof *E);
        const char *Names[] = {"WINDOWS BOOT MANAGER","UBUNTU","UEFI SHELL","MEMTEST86+","RESCUE ENVIRONMENT","NETWORK BOOT (IPV4)","USB STORAGE DEVICE","OLD LINUX 5.15 LTS","RECOVERY PARTITION","DIAGNOSTICS"};
        const char *N = Names[i % 10]; int j = 0; for (; N[j]; j++) E->Name[j] = N[j]; E->Name[j] = 0;
        const char *P = "\\EFI\\BOOT\\BOOTX64.EFI"; for (j = 0; P[j]; j++) E->Path[j] = P[j];
        E->Type = (i % 2) ? BOOT_ENTRY_FIRMWARE : BOOT_ENTRY_EFI_APPLICATION;
        M->Count++;
    }
    return EFI_SUCCESS;
}
EFI_STATUS BootActionReboot(EFI_SYSTEM_TABLE *S) { (void)S; printf("ACTION: reboot\n"); return EFI_UNSUPPORTED; }
EFI_STATUS BootActionShutdown(EFI_SYSTEM_TABLE *S) { (void)S; printf("ACTION: shutdown\n"); return EFI_UNSUPPORTED; }
EFI_STATUS BootActionFirmwareSettings(EFI_SYSTEM_TABLE *S) { (void)S; return EFI_UNSUPPORTED; }
EFI_STATUS BootActionLaunch(EFI_HANDLE I, EFI_HANDLE D, const CHAR16 *P, EFI_SYSTEM_TABLE *S) { (void)I;(void)D;(void)P;(void)S; printf("ACTION: launch app\n"); return EFI_SUCCESS; }
EFI_STATUS BootActionLaunchDevicePath(EFI_HANDLE I, EFI_DEVICE_PATH_PROTOCOL *D, EFI_SYSTEM_TABLE *S) { (void)I;(void)D;(void)S; printf("ACTION: launch devpath\n"); return EFI_LOAD_ERROR; }

int gExtraEntries = 3;

static void K(unsigned long long t, unsigned short scan, unsigned short ch) { Keys[KeyCount].T = t; Keys[KeyCount].Scan = scan; Keys[KeyCount].Ch = ch; KeyCount++; }
static void Shot(unsigned long long t, const char *n) { Shots[ShotCount].T = t; strcpy(Shots[ShotCount].Name, n); Shots[ShotCount].Done = 0; ShotCount++; }

int main(int argc, char **argv)
{
    INIT_OUT();
    const char *Scenario = argc > 1 ? argv[1] : "basic";
    if (argc > 2) W = atoi(argv[2]);
    if (argc > 3) H = atoi(argv[3]);
    if (argc > 4) Fmt = atoi(argv[4]);
    if (argc > 5) gExtraEntries = atoi(argv[5]);

    Fb = calloc((size_t)W * H, 4); Prev = calloc((size_t)W * H, 4);
    GInfo.HorizontalResolution = W; GInfo.VerticalResolution = H; GInfo.PixelsPerScanLine = W; GInfo.PixelFormat = Fmt;
    GMode.Info = &GInfo; GMode.FrameBufferBase = (UINT64)(UINTN)Fb; GMode.FrameBufferSize = (UINTN)W * H * 4; GMode.MaxMode = 1;
    Gop.Mode = &GMode;

    static EFI_BOOT_SERVICES BS; static EFI_SYSTEM_TABLE ST; static EFI_SIMPLE_TEXT_INPUT_PROTOCOL In;
    KeyEv = (EFI_EVENT)malloc(8); PaceEv = (EFI_EVENT)malloc(8);
    BS.AllocatePool = Alloc; BS.FreePool = Free; BS.Stall = StallFn; BS.CreateEvent = CreateEv;
    BS.SetTimer = SetTimerFn; BS.CloseEvent = CloseEv; BS.WaitForEvent = WaitEv;
    In.ReadKeyStroke = ReadKey; In.WaitForKey = KeyEv;
    ST.BootServices = &BS; ST.ConIn = &In;

    char cmd[128]; snprintf(cmd, sizeof cmd, "mkdir -p %s", OutDir); (void)!system(cmd);

    const unsigned short DOWN = 2, UP = 1, END = 6, HOME = 5;
    NavStart = 1500000; NavEnd = 1500000;
    if (!strcmp(Scenario, "intro")) {
        for (int i = 0; i <= 9; i++) { char n[32]; snprintf(n, sizeof n, "intro_%02d", i); Shot(100000ULL * i + 30000, n); }
        Shot(1200000, "intro_done"); K(1600000, 0, '\r');
    } else if (!strcmp(Scenario, "nav")) {
        Shot(1200000, "nav_0");
        K(1500000, DOWN, 0);  Shot(1520000, "nav_down_a"); Shot(1560000, "nav_down_b"); Shot(1900000, "nav_1");
        K(2000000, DOWN, 0); K(2030000, DOWN, 0); K(2060000, DOWN, 0); Shot(2100000, "nav_burst"); Shot(2600000, "nav_4");
        NavStart = 1500000; NavEnd = 2800000;
        K(3000000, END, 0); Shot(3400000, "nav_end");
        K(3600000, HOME, 0); Shot(4000000, "nav_home");
        K(4200000, '\0', '\r'); /* ORIXIN OS */
        Keys[KeyCount - 1].Scan = 0; Keys[KeyCount - 1].Ch = '\r';
    } else if (!strcmp(Scenario, "debug")) {
        K(1300000, DOWN, 0); Shot(1700000, "debug_sel"); K(1900000, 0, '\r');
    } else if (!strcmp(Scenario, "fail")) {
        K(1300000, DOWN, 0); K(1320000, DOWN, 0); Shot(1700000, "pre_restart"); K(1800000, 0, '\r');
        Shot(2400000, "restart_failed"); Shot(6000000, "restart_failed_gone"); K(6500000, UP, 0); K(6600000, UP, 0); K(6700000, 0, '\r');
    } else if (!strcmp(Scenario, "many")) {
        Shot(1300000, "many_0"); for (int i = 0; i < 9; i++) K(1500000 + i * 40000, DOWN, 0);
        Shot(1700000, "many_mid"); Shot(2300000, "many_9"); K(2500000, END, 0); Shot(3100000, "many_end"); K(3300000, 0, '\r');
    }

    Gop.Mode = &GMode;
    gNow = 0;
    clock_gettime(CLOCK_MONOTONIC, &LastTs);
    EFI_STATUS S = BootMenuRun((EFI_HANDLE)1, &ST, &Gop);
    Dump("final");
    printf("scenario=%s %ux%u fmt=%u status=%llx mode=%u frames=%llu end_t=%llums\n", Scenario, W, H, Fmt,
           (unsigned long long)S, BootMenuGetBootMode(), FrameCount, gNow / 1000);
    if (NavFrames) printf("nav window: %llu frames, avg changed px/frame=%llu, worst=%llu (%.2f%% of screen)\n",
           NavFrames, SumChanged / NavFrames, WorstChanged, 100.0 * WorstChanged / (W * H));
    printf("host render time per frame: avg %.3f ms, max %.3f ms\n", SumFrameMs / (TimedFrames ? TimedFrames : 1), MaxFrameMs);
    return 0;
}
