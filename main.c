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

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "snd2nes.h"

static char program_version[] = "snd2nes 1.0";

/* Prints usage message and exits. */
static void usage(void)
{
    printf(
        "Usage: snd2nes [--note-delta=DELTA] [--hertz-delta=DELTA]\n"
        "               [--multi] [--output=FILE] [--verbose]\n"
        "               [--help] [--usage] [--version]\n"
        "               FILE\n");
    exit(0);
}

/* Prints help message and exits. */
static void help(void)
{
    printf("Usage: snd2nes [OPTION...] FILE\n"
           "snd2nes converts sound files to NES DMC format.\n\n"
           "Options:\n\n"
           "  --note-delta=DELTA              Transpose note by DELTA\n"
           "  --hertz-delta=DELTA             Transpose base hertz by DELTA\n"
           "  --multi                         Create multiple samples\n"
           "  --output=FILE                   Store output in FILE\n"
           "  --verbose                       Print progress information to standard output\n"
           "  --help                          Give this help list\n"
           "  --usage                         Give a short usage message\n"
           "  --version                       Print program version\n");
    exit(0);
}

/* Prints version and exits. */
static void version(void)
{
    printf("%s\n", program_version);
    exit(0);
}

static int parse_delta(const char *value)
{
    char *end;
    errno = 0;
    long delta = strtol(value, &end, 0);
    if (errno == ERANGE || value == end || *end || delta < INT_MIN || delta > INT_MAX) {
        fprintf(stderr, "snd2nes: invalid pitch delta '%s'\n", value);
        exit(EXIT_FAILURE);
    }
    return (int)delta;
}

int main(int argc, char *argv[])
{
    int verbose = 0;
    const char *input = NULL;
    const char *output = NULL;
    int note_delta = 3;
    int hz_delta = 48;
    int multi = 0;

    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (!strncmp(arg, "--note-delta=", 13)) {
            note_delta = parse_delta(arg + 13);
        } else if (!strncmp(arg, "--hertz-delta=", 14)) {
            hz_delta = parse_delta(arg + 14);
        } else if (!strcmp(arg, "--multi")) {
            multi = 1;
        } else if (!strncmp(arg, "--output=", 9)) {
            output = arg + 9;
        } else if (!strcmp(arg, "--verbose")) {
            verbose = 1;
        } else if (!strcmp(arg, "--help")) {
            help();
        } else if (!strcmp(arg, "--usage")) {
            usage();
        } else if (!strcmp(arg, "--version")) {
            version();
        } else if (!strncmp(arg, "--", 2)) {
            fprintf(stderr, "snd2nes: unrecognized option '%s'\n", arg);
            return EXIT_FAILURE;
        } else if (input) {
            fprintf(stderr, "snd2nes: expected a single input file\n");
            return EXIT_FAILURE;
        } else {
            input = arg;
        }
    }
    if (!input) {
        fprintf(stderr, "snd2nes: no filename given\n");
        return EXIT_FAILURE;
    }
    struct stat src, dst;
    if (output && stat(input, &src) == 0 && stat(output, &dst) == 0 &&
        src.st_dev == dst.st_dev && src.st_ino == dst.st_ino) {
        fprintf(stderr, "snd2nes: input and output must be different files\n");
        return EXIT_FAILURE;
    }
    return snd2nes(input, output, note_delta, hz_delta, multi, verbose);
}
