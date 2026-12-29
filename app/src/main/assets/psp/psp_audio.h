/*
 * Real-time PSP PCM synthesizer + dynamic chiptune BGM sequencer (44.1kHz stereo).
 * Zero external WAV/OGG assets needed - compiles cleanly on PSPSDK / PPSSPP.
 */
#ifndef PSP_AUDIO_H
#define PSP_AUDIO_H

#include <pspkernel.h>
#include <pspaudio.h>
#include <stdint.h>
#include <math.h>

#define AUDIO_SAMPLES 512
#define AUDIO_SR 44100.0f
#define AUDIO_PI2 6.2831853f
#define MAX_VOICES 6

enum SfxId {
    SFX_SHOOT = 0,
    SFX_BOUNCE,
    SFX_HIT,
    SFX_DIE,
    SFX_HURT,
    SFX_COIN,
    SFX_HEART,
    SFX_RELIC,
    SFX_BOMB,
    SFX_UNLOCK,
    SFX_SECRET,
    SFX_BOSS_ROAR,
    SFX_LASER,
    SFX_UI,
    SFX_SLOT_WIN,
    SFX_ACTIVE,
};

enum BgmMode {
    BGM_MENU = 0,
    BGM_DUNGEON = 1,
    BGM_BOSS = 2,
    BGM_SECRET = 3,
};

typedef struct {
    int active;
    float phase;
    float freq;
    float end_freq;
    float env;
    float decay;
    float vol;
    float noise;
} Voice;

static volatile int g_audioRun = 0;
static volatile int g_audioMuted = 0;
static volatile int g_bgmVol = 100;
static volatile int g_sfxVol = 100;
static volatile int g_bgmMode = BGM_MENU;
static int g_audioChannel = -1;
static int g_audioThread = -1;
static Voice g_voices[MAX_VOICES];
static int16_t g_audioBuf[2][AUDIO_SAMPLES * 2];
static uint32_t g_sndRng = 0xCAFE1234u;

/* Sequencer state */
static float g_seqTimer = 0.0f;
static int g_seqStep = 0;
static float g_leadPhase = 0.0f;
static float g_bassPhase = 0.0f;
static float g_noteEnv = 0.0f;
static float g_bassEnv = 0.0f;
static float g_curLeadHz = 293.66f;
static float g_curBassHz = 73.42f;

/* Gothic D-minor / Phrygian chiptune patterns (Hz) */
static const float BGM_MENU_LEAD[8]   = {293.7f, 349.2f, 440.0f, 349.2f, 261.6f, 329.6f, 392.0f, 329.6f};
static const float BGM_MENU_BASS[8]   = { 73.4f,  73.4f,  73.4f,  73.4f,  65.4f,  65.4f,  65.4f,  65.4f};

static const float BGM_DUNG_LEAD[8]   = {293.7f, 0.0f, 311.1f, 349.2f, 293.7f, 220.0f, 233.1f, 0.0f};
static const float BGM_DUNG_BASS[8]   = { 73.4f, 73.4f,  87.3f,  73.4f,  65.4f,  65.4f,  58.3f, 82.4f};

static const float BGM_BOSS_LEAD[8]   = {440.0f, 466.2f, 440.0f, 349.2f, 523.3f, 466.2f, 392.0f, 440.0f};
static const float BGM_BOSS_BASS[8]   = {110.0f, 110.0f, 116.5f, 110.0f,  98.0f,  98.0f, 116.5f, 82.4f};

static const float BGM_SEC_LEAD[8]    = {523.3f, 659.3f, 784.0f, 659.3f, 493.9f, 622.3f, 740.0f, 587.3f};
static const float BGM_SEC_BASS[8]    = {130.8f, 130.8f, 130.8f, 130.8f, 123.5f, 123.5f, 123.5f, 123.5f};

static float snd_noise(void) {
    g_sndRng ^= g_sndRng << 13;
    g_sndRng ^= g_sndRng >> 17;
    g_sndRng ^= g_sndRng << 5;
    return ((float)(g_sndRng & 0xFFFFu) / 32767.5f) - 1.0f;
}

static void sfx_trigger(int id) {
    if (g_audioMuted || !g_audioRun) return;
    int slot = -1;
    float minEnv = 9.0f;
    for (int i = 0; i < MAX_VOICES; i++) {
        if (!g_voices[i].active) { slot = i; break; }
        if (g_voices[i].env < minEnv) { minEnv = g_voices[i].env; slot = i; }
    }
    if (slot < 0) return;

    Voice *v = &g_voices[slot];
    v->phase = 0.0f;
    v->env = 1.0f;
    v->noise = 0.0f;
    switch (id) {
        case SFX_SHOOT:     v->freq = 500.0f; v->end_freq = 180.0f; v->decay = 14.0f; v->vol = 0.22f; v->noise = 0.12f; break;
        case SFX_BOUNCE:    v->freq = 320.0f; v->end_freq = 640.0f; v->decay = 18.0f; v->vol = 0.18f; break;
        case SFX_HIT:       v->freq = 280.0f; v->end_freq = 120.0f; v->decay = 18.0f; v->vol = 0.24f; v->noise = 0.28f; break;
        case SFX_DIE:       v->freq = 240.0f; v->end_freq =  60.0f; v->decay =  6.5f; v->vol = 0.34f; v->noise = 0.45f; break;
        case SFX_HURT:      v->freq = 190.0f; v->end_freq =  52.0f; v->decay =  5.0f; v->vol = 0.40f; v->noise = 0.38f; break;
        case SFX_COIN:      v->freq = 980.0f; v->end_freq = 1320.0f; v->decay = 9.0f; v->vol = 0.24f; break;
        case SFX_HEART:     v->freq = 520.0f; v->end_freq = 820.0f; v->decay =  6.0f; v->vol = 0.26f; break;
        case SFX_RELIC:     v->freq = 440.0f; v->end_freq = 1046.0f; v->decay = 2.6f; v->vol = 0.32f; break;
        case SFX_BOMB:      v->freq = 140.0f; v->end_freq =  32.0f; v->decay =  2.8f; v->vol = 0.55f; v->noise = 0.70f; break;
        case SFX_UNLOCK:    v->freq = 600.0f; v->end_freq = 920.0f; v->decay =  7.0f; v->vol = 0.26f; break;
        case SFX_SECRET:    v->freq = 392.0f; v->end_freq = 784.0f; v->decay =  2.1f; v->vol = 0.32f; break;
        case SFX_BOSS_ROAR: v->freq = 160.0f; v->end_freq =  44.0f; v->decay =  2.4f; v->vol = 0.42f; v->noise = 0.42f; break;
        case SFX_LASER:     v->freq = 780.0f; v->end_freq = 660.0f; v->decay = 20.0f; v->vol = 0.14f; v->noise = 0.20f; break;
        case SFX_SLOT_WIN:  v->freq = 660.0f; v->end_freq = 1320.0f; v->decay = 4.2f; v->vol = 0.30f; break;
        case SFX_ACTIVE:    v->freq = 350.0f; v->end_freq = 880.0f; v->decay =  4.5f; v->vol = 0.28f; break;
        default:            v->freq = 540.0f; v->end_freq = 400.0f; v->decay = 22.0f; v->vol = 0.18f; break;
    }
    v->active = 1;
}

static void step_bgm(void) {
    int m = g_bgmMode;
    float stepDur = (m == BGM_BOSS) ? 0.14f : (m == BGM_MENU ? 0.36f : (m == BGM_SECRET ? 0.30f : 0.25f));
    g_seqTimer += 1.0f / AUDIO_SR;
    if (g_seqTimer >= stepDur) {
        g_seqTimer -= stepDur;
        int idx = g_seqStep & 7;
        g_seqStep++;
        const float *leads = (m == BGM_BOSS) ? BGM_BOSS_LEAD : (m == BGM_MENU ? BGM_MENU_LEAD : (m == BGM_SECRET ? BGM_SEC_LEAD : BGM_DUNG_LEAD));
        const float *basses = (m == BGM_BOSS) ? BGM_BOSS_BASS : (m == BGM_MENU ? BGM_MENU_BASS : (m == BGM_SECRET ? BGM_SEC_BASS : BGM_DUNG_BASS));
        if (leads[idx] > 1.0f) { g_curLeadHz = leads[idx]; g_noteEnv = 1.0f; }
        g_curBassHz = basses[idx];
        g_bassEnv = 1.0f;
    }
}

static int audio_thread_fn(SceSize args, void *argp) {
    (void)args; (void)argp;
    int flip = 0;
    while (g_audioRun) {
        int16_t *out = g_audioBuf[flip];
        for (int s = 0; s < AUDIO_SAMPLES; s++) {
            float mix = 0.0f;
            if (!g_audioMuted) {
                float bgmGain = (float)g_bgmVol * 0.01f;
                float sfxGain = (float)g_sfxVol * 0.01f;
                /* Dynamic chiptune BGM layer (soft triangle bass + crisp pulse arp) */
                step_bgm();
                if (g_curLeadHz > 1.0f && g_noteEnv > 0.01f) {
                    g_leadPhase += g_curLeadHz / AUDIO_SR;
                    if (g_leadPhase >= 1.0f) g_leadPhase -= 1.0f;
                    float sq = (g_leadPhase < (g_bgmMode == BGM_SECRET ? 0.5f : 0.25f)) ? 1.0f : -1.0f;
                    mix += sq * g_noteEnv * (g_bgmMode == BGM_BOSS ? 0.055f : 0.042f) * bgmGain;
                    g_noteEnv -= (g_bgmMode == BGM_BOSS ? 6.5f : 4.2f) / AUDIO_SR;
                    if (g_noteEnv < 0.0f) g_noteEnv = 0.0f;
                }
                if (g_bassEnv > 0.01f) {
                    g_bassPhase += g_curBassHz / AUDIO_SR;
                    if (g_bassPhase >= 1.0f) g_bassPhase -= 1.0f;
                    float tri = (g_bassPhase < 0.5f) ? (g_bassPhase * 4.0f - 1.0f) : (3.0f - g_bassPhase * 4.0f);
                    mix += tri * g_bassEnv * (g_bgmMode == BGM_BOSS ? 0.095f : 0.075f) * bgmGain;
                    g_bassEnv -= 3.2f / AUDIO_SR;
                    if (g_bassEnv < 0.0f) g_bassEnv = 0.0f;
                }

                /* Foreground SFX voices */
                for (int i = 0; i < MAX_VOICES; i++) {
                    Voice *v = &g_voices[i];
                    if (!v->active) continue;
                    float f = v->end_freq + (v->freq - v->end_freq) * v->env;
                    v->phase += (AUDIO_PI2 * f) / AUDIO_SR;
                    if (v->phase > AUDIO_PI2) v->phase -= AUDIO_PI2;
                    float tone = sinf(v->phase) * (1.0f - v->noise);
                    float n = snd_noise() * v->noise;
                    mix += (tone + n) * v->env * v->vol * sfxGain;
                    v->env -= v->decay / AUDIO_SR;
                    if (v->env <= 0.0f) { v->env = 0.0f; v->active = 0; }
                }
            }
            if (mix > 1.0f) mix = 1.0f;
            if (mix < -1.0f) mix = -1.0f;
            int16_t samp = (int16_t)(mix * 28000.0f);
            out[s * 2] = samp;
            out[s * 2 + 1] = samp;
        }
        sceAudioOutputBlocking(g_audioChannel, PSP_AUDIO_VOLUME_MAX, out);
        flip ^= 1;
    }
    return 0;
}

static void psp_audio_init(void) {
    g_audioChannel = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, AUDIO_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
    if (g_audioChannel < 0) return;
    g_audioRun = 1;
    g_audioThread = sceKernelCreateThread("audio_thread", audio_thread_fn, 0x12, 0x4000, 0, 0);
    if (g_audioThread >= 0) {
        sceKernelStartThread(g_audioThread, 0, 0);
    } else {
        sceAudioChRelease(g_audioChannel);
        g_audioChannel = -1;
        g_audioRun = 0;
    }
}

static void psp_audio_shutdown(void) {
    g_audioRun = 0;
    if (g_audioChannel >= 0) {
        sceAudioChRelease(g_audioChannel);
        g_audioChannel = -1;
    }
}

#endif
