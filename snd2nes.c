/*
    This file is part of snd2nes.

    snd2nes is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    snd2nes is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with snd2nes.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <math.h>
#include <sndfile.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "snd2nes.h"

/**
  Prints \a size bytes of data defined by \a buf to \a out.
*/
static void print_chunk(FILE *out, const char *label,
                        const unsigned char *buf, size_t size, size_t cols)
{
    size_t i, j, m;
    size_t pos = 0;
    if (label)
        fprintf(out, "%s:\n", label);
    for (i = 0; i < size / cols; ++i) {
        fprintf(out, ".db ");
        for (j = 0; j < cols-1; ++j)
            fprintf(out, "$%.2X,", buf[pos++]);
        fprintf(out, "$%.2X\n", buf[pos++]);
    }
    m = size % cols;
    if (m > 0) {
        fprintf(out, ".db ");
        for (j = 0; j < m-1; ++j)
            fprintf(out, "$%.2X,", buf[pos++]);
        fprintf(out, "$%.2X\n", buf[pos++]);
    }
}

/* Store the bits least significant first, padding each sample to 64 bytes. */
static int convert_to_dmc(const SF_INFO *info, const short *frames, float step,
                          unsigned char **data, size_t *size)
{
    if (!isfinite(step) || step <= 0) {
        fprintf(stderr, "snd2nes: invalid pitch adjustment\n");
        return 0;
    }

    size_t capacity = 0;
    size_t bits = 0;
    short prev = 0;
    unsigned int bit = 0;
    float pos = 0;
    while ((double)pos < (double)info->frames) {
        if (bits / 8 == capacity) {
            size_t next = capacity ? capacity * 2 : 1024;
            unsigned char *buf = realloc(*data, next);
            if (!buf) {
                fprintf(stderr, "snd2nes: cannot allocate sample buffer\n");
                return 0;
            }
            memset(buf + capacity, 0, next - capacity);
            *data = buf;
            capacity = next;
        }
        short curr = frames[(size_t)pos * (size_t)info->channels];
        bit = curr == prev ? bit ^ 1u : (unsigned int)(curr > prev);
        (*data)[bits / 8] |= (unsigned char)(bit << (bits % 8));
        ++bits;
        prev = curr;

        float next_pos = pos + step;
        if (next_pos == pos) {
            fprintf(stderr, "snd2nes: pitch adjustment cannot advance through sample\n");
            return 0;
        }
        pos = next_pos;
    }
    *size = ((bits + 511) / 512) * 64;
    return 1;
}

static float note_hz(double note)
{
    return (float)(pow(2, (note - 57) / 12.0) * 440);
}

static void print_sample_table(const char *table_label, const char *sample_label_prefix,
                               unsigned char initial_level, FILE *out)
{
    static const unsigned char freqs[] = {
        0,0,
        1,1,
        2,2,
        3,3,
        4,4,
        5,5,
        6,
        7,7,
        8,8,8,
        9,9,
        10,10,
        11,11,11,
        12,12,12,12,
        13,13,13,
        14,14,14,14,14,
        15,15,15,15,15
    };
    static const unsigned char samples[] = {
        4,3,
        4,3,
        4,3,
        4,3,
        4,3,
        4,3,
        4,
        4,3,
        4,3,2,
        4,3,
        4,3,
        4,3,2,
        4,3,2,1,
        4,3,2,
        4,3,2,1,0,
        4,3,2,1,0
    };
    static const char letters[] = "C-C#D-D#E-F-F#G-G#A-A#B-";
    int i;
    if (table_label)
        fprintf(out, "%s:\n", table_label);
    for (i = 0; i < 42; ++i) {
        unsigned char f = freqs[i];
        unsigned char s = samples[i];
        int note = i + 55;
        int j = note % 12;
        fprintf(out, ".db $%.2X,$%.2X,(%s%d-$C000)/64,(%s%d-%s%d)/16-1 ; %.2X=%c%c%d\n",
                f, initial_level, sample_label_prefix, s, sample_label_prefix,
                s+1, sample_label_prefix, s, i, letters[j*2], letters[j*2+1], note / 12);
    }
}

int snd2nes(const char *input_filename, const char *output_filename,
            int note_delta, int hz_delta, int multi, int verbose)
{
    SF_INFO info = {0};
    SNDFILE *sf = sf_open(input_filename, SFM_READ, &info);
    if (!sf) {
        fprintf(stderr, "snd2nes: failed to open '%s' for reading\n", input_filename);
        return EXIT_FAILURE;
    }
    if (info.frames <= 0 || info.channels <= 0 || info.samplerate <= 0 ||
        (uintmax_t)info.frames > SIZE_MAX / sizeof(short) / (size_t)info.channels) {
        fprintf(stderr, "snd2nes: empty or invalid audio input\n");
        sf_close(sf);
        return EXIT_FAILURE;
    }

    short *frames = malloc((size_t)info.frames * (size_t)info.channels * sizeof(short));
    if (!frames) {
        fprintf(stderr, "snd2nes: cannot allocate audio buffer\n");
        sf_close(sf);
        return EXIT_FAILURE;
    }
    sf_count_t count = sf_readf_short(sf, frames, info.frames);
    if (sf_close(sf) != 0 || count != info.frames) {
        fprintf(stderr, "snd2nes: failed to read '%s'\n", input_filename);
        free(frames);
        return EXIT_FAILURE;
    }

    const int samples = multi ? 5 : 1;
    unsigned char *bufs[5] = {0};
    size_t sizes[5];
    unsigned char initial_level = (unsigned char)((frames[0] + 0x8000) / 256);
    float base_hz = note_hz(96) + (float)hz_delta;
    float rate = (float)info.samplerate;
    int result = EXIT_FAILURE;
    for (int i = 0; i < samples; ++i) {
        float hz = note_hz(96.0 + note_delta - i);
        /* Keep the original single-precision rounding at the playback rate. */
        float step = (hz / base_hz) * rate / rate;
        if (!convert_to_dmc(&info, frames, step, &bufs[i], &sizes[i]))
            goto cleanup;
    }

    FILE *out = output_filename ? fopen(output_filename, "w") : stdout;
    if (!out) {
        fprintf(stderr, "snd2nes: failed to open '%s' for writing\n", output_filename);
        goto cleanup;
    }
    if (verbose)
        printf("; converted %lld frames into %d sample(s)\n", (long long)count, samples);
    if (multi)
        fprintf(out, ".public dmc_sample_table\n");
    for (int i = 0; i < samples; ++i) {
        char label[32];
        snprintf(label, sizeof label, "sample%d", i);
        print_chunk(out, label, bufs[i], sizes[i], 16);
    }
    if (multi) {
        fprintf(out, "sample5:\n");
        print_sample_table("dmc_sample_table", "sample", initial_level, out);
    } else {
        fprintf(out, "; values to write to $4010-$4013\n");
        fprintf(out, ".db $0F,$%.2X,(sample0-$C000)/64,$%.2zX\n",
                (unsigned int)initial_level, sizes[0] / 16 - 1);
    }
    int failed = ferror(out);
    if (fclose(out) != 0 || failed) {
        fprintf(stderr, "snd2nes: failed to write output\n");
        goto cleanup;
    }
    result = EXIT_SUCCESS;

cleanup:
    for (int i = 0; i < samples; ++i)
        free(bufs[i]);
    free(frames);
    return result;
}
