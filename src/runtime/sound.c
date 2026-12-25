/*
 * sound.c - the game's music and effects.
 *
 * H.U.R.L. plays through John W. Ratcliff's drivers for real mode: DIGPAK (SOUNDRV.COM, one of the
 * disc's files per card) for the effects and MIDPAK (MIDPAK.COM, with a Miles driver, MIDPAK.ADV, and
 * its timbres) for the songs, both asked on int 66h. INSTALL picks and copies them, and the game loads
 * them; but when they are resident already it uses those: it looks at the vector of int 66h and wants
 * "MIDI" six bytes before the handler. sound_resident puts that there, with a handler of the host's.
 *
 * So no driver runs. The effects are the .SND files, 8-bit at 11 kHz, played by the mixer (audio.c); the
 * songs are XMIDI, played on an OPL3 by pcrecomp's mss_xmidi.c with the timbres the installer gives an FM
 * card (FAT.OPL). What a function does was read from SMIDPAK.COM.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "recomp_types.h"
#include "dos32.h"
#include "audio.h"
#include "sound.h"

void mss_install_mdi_file(void (*)(void));       /* mss_xmidi.c: cdecl, on the guest's stack */
void mss_set_gtl_prefix(void (*)(void));
void mss_allocate_sequence(void (*)(void));
void mss_init_sequence(void (*)(void));
void mss_start_sequence(void (*)(void));
void mss_stop_sequence(void (*)(void));
void mss_resume_sequence(void (*)(void));
void mss_sequence_status(void (*)(void));
void mss_set_sequence_volume(void (*)(void));
int mss_log;                                     /* mss.c has it, which is not linked */

#define TAG     0x7000u           /* below what programs get, above the BIOS's */
#define HANDLER (TAG + 6)
#define PREFIX  (TAG + 0x10)

static uint32_t seq, song;        /* the song's handle, and where its XMIDI is */
static int clip, volume = 100;

static uint32_t ail(void (*f)(void (*)(void)), uint32_t a, uint32_t b, uint32_t c) {
    uint32_t esp = g_esp, eax = g_eax, v;
    uint32_t arg[4] = { 0, a, b, c };
    g_esp = (g_esp - 64) & ~3u;
    memcpy(dos32_mem(g_esp), arg, sizeof arg);
    f(NULL);
    v = g_eax;
    g_esp = esp; g_eax = eax;
    return v;
}

static void set_volume(int percent, int ms) {
    volume = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    if (seq) ail(mss_set_sequence_volume, seq, volume * 127 / 100, ms);
}

/* The handler: the registers are the caller's, and the frame is an interrupt's. */
static void int66(void) {
    uint32_t p;
    switch (g_eax & 0xFFFF) {
    /* DIGPAK */
    case 0x688: case 0x68B:       /* play: ds:esi has the clip's far address, its length (a word), its rate at +10 */
        p = g_esi;
        audio_stop(clip);
        clip = audio_play_ch(dos32_mem(*(uint16_t*)dos32_mem(p) + *(uint16_t*)dos32_mem(p + 2) * 16u), *(uint16_t*)dos32_mem(p + 4),
                             8, 0, 1, *(uint16_t*)dos32_mem(p + 10), 127, 64, 0);
        if (getenv("HURL_SOUND_LOG")) fprintf(stderr, "[sound] %.2fs clip of %u bytes at %u Hz\n", dos32_time(), *(uint16_t*)dos32_mem(p + 4), *(uint16_t*)dos32_mem(p + 10));
        g_eax = 0; break;
    case 0x689: g_eax = audio_playing(clip) != 0; g_ebx = 340; g_edx = 0; break;    /* playing? and the version, 3.40 */
    case 0x68A: case 0x6A0: break;                              /* the clip is as the mixer wants it; no DMA to hold back */
    case 0x68C: g_eax = 1; g_ebx = g_ecx = 0; break;            /* it plays while the program runs on */
    case 0x68F: audio_stop(clip); clip = 0; g_eax = 0; break;
    /* MIDPAK */
    case 0x701: g_eax = 1; break;                               /* DIGPAK is there too */
    case 0x702: g_eax = seq && ail(mss_init_sequence, seq, song, g_ebx & 0xFFFF);     /* play sequence bx */
        if (g_eax) { ail(mss_start_sequence, seq, 0, 0); set_volume(volume, 0); }
        break;
    case 0x703: break;                                          /* the song for after a trigger; no song has one */
    case 0x704:                                                 /* a song: cx:bx, di:si bytes */
        if (!seq) {
            strcpy((char*)dos32_mem(PREFIX), "FAT");
            ail(mss_set_gtl_prefix, PREFIX, 0, 0);
            seq = ail(mss_allocate_sequence, ail(mss_install_mdi_file, 0, 0, 0), 0, 0);
        }
        if (seq) ail(mss_stop_sequence, seq, 0, 0);
        song = (g_ecx & 0xFFFF) * 16 + (g_ebx & 0xFFFF);
        if (getenv("HURL_SOUND_LOG")) fprintf(stderr, "[sound] %.2fs song of %u bytes\n", dos32_time(), (g_edi << 16) + (g_esi & 0xFFFF));
        g_eax = 1; break;
    case 0x705: if (seq) ail(mss_stop_sequence, seq, 0, 0); break;
    case 0x70B: if (seq) ail(mss_resume_sequence, seq, 0, 0); break;
    case 0x70C: g_eax = seq && ail(mss_sequence_status, seq, 0, 0) == 4; break;
    case 0x70F: set_volume((int16_t)g_ebx, (uint16_t)g_ecx); g_eax = 0; break;
    default: fprintf(stderr, "[sound] int 66h ax=%04X is not answered\n", g_eax & 0xFFFF); g_eax = 0;
    }
    g_esp += 12;                  /* iretd */
}

void (*sound_code_at(uint32_t va))(void) { return va == HANDLER ? int66 : NULL; }

void sound_resident(void) {
    uint32_t a = g_eax, b = g_ebx, c = g_ecx, d = g_edx;
    memcpy(dos32_mem(TAG), "MIDIKR", 6);
    *(uint32_t*)dos32_mem(0x66 * 4) = (TAG >> 4) << 16 | 6;     /* the real-mode vector, which the game reads */
    g_eax = 0x0205; g_ebx = 0x66; g_ecx = g_seg_cs; g_edx = HANDLER;
    recomp_int(0x31);
    g_eax = a; g_ebx = b; g_ecx = c; g_edx = d;
}

void sound_advance(double t) {
    static double mixed;
    static int16_t block[2 * 256];
    if (audio_live()) return;
    for (; mixed + 256.0 / audio_rate() <= t; mixed += 256.0 / audio_rate()) audio_render(block, 256);
}
