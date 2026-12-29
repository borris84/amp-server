/**
 * Copyright (C) 2026, Patrick Perdue, N2DYI
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
/*
 Speaks with Kanti Tiny (Apache-2.0, kanti-tts/), for SpeechService:

   amp-server-kanti <speed in %> <pitch in %>  < text  > 24 kHz mono, 16 bits

 Before the audio come 4 bytes (least significant first): about how many samples there will be.
 The audio is written as it is made, so that it can be played before all of it is there.

 Kanti has one speed and one pitch. CMakeLists.txt puts two calls in its engine: one for
 the length of each sound before the voice is made (so nothing is stretched afterwards),
 and one factor for the pitch.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kt.h"

float amp_kanti_pitch = 1.0f;
static float tempo = 1.0f;

/* How much longer the whole text is than the first piece of it (0: the header is written) */
static float pieces = 1.0f;

static void header(const uint8_t* len, int n) {
    uint32_t frames = 0;
    if (pieces == 0.0f)
        return;
    for (int i = 0; i < n; i++)
        frames += len[i];
    const uint32_t samples = (uint32_t)((float)frames * pieces) * 384;
    for (int i = 0; i < 4; i++)
        putchar((int)(samples >> (8 * i) & 255));
    pieces = 0.0f;
}

/* The sounds' lengths, in frames of 16 ms. What is rounded off goes to the next one. */
void amp_kanti_lengths(uint8_t* len, int n) {
    if (tempo == 1.0f) {
        header(len, n);
        return;
    }
    float left = 0.0f;
    for (int i = 0; i < n; i++) {
        if (len[i] == 0)
            continue;
        const float want = (float)len[i] / tempo + left;
        int v = (int)(want + 0.5f);
        /* (every sound stays) */
        if (v < 1) v = 1;
        if (v > 255) v = 255;
        left = want - (float)v;
        if (left < -1.0f) left = -1.0f;
        if (left > 1.0f) left = 1.0f;
        len[i] = (uint8_t)v;
    }
    header(len, n);
}

static void sink(const int16_t* pcm, int n, void* user) {
    fwrite(pcm, 2, (size_t)n, (FILE*)user);
    fflush((FILE*)user);
}

static float percent(const char* s) {
    const float v = (float)atof(s) / 100.0f;
    return v < 0.25f ? 0.25f : v > 4.0f ? 4.0f : v;
}

int main(int argc, char** argv) {
    static char text[16384];
    if (argc != 3) {
        fprintf(stderr, "usage: amp-server-kanti <speed %%> <pitch %%> < text > audio\n");
        return 2;
    }
    tempo = percent(argv[1]);
    amp_kanti_pitch = percent(argv[2]);
    text[fread(text, 1, sizeof(text) - 1, stdin)] = 0;

    /* The engine takes about 1000 sounds at a time: a long text goes in pieces, up to
       the end of a sentence, or else a space */
    const size_t MOST = 500;
    int samples = 0;
    char* at = text;
    while (*at) {
        size_t n = strlen(at);
        if (n > MOST) {
            size_t space = 0, sentence = 0;
            for (size_t i = 1; i < MOST; i++)
                if (at[i] == ' ') {
                    space = i;
                    if (strchr(".!?", at[i - 1]))
                        sentence = i;
                }
            n = sentence ? sentence : space ? space : MOST;
        }
        if (pieces != 0.0f)
            pieces = (float)strlen(at) / (float)n;
        const char next = at[n];
        at[n] = 0;
        /* (always the same seed: the same text is the same audio) */
        const int rc = kt_say(at, 0x5EED1234u, sink, stdout);
        if (rc > 0)
            samples += rc;
        at[n] = next;
        at += n;
    }
    return samples > 0 && fflush(stdout) == 0 ? 0 : 1;
}
