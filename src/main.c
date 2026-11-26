#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "focus_mode.h"
#include "scheduler.h"

static void print_usage(const char *programName) {
    fprintf(stderr,
            "Usage:\n"
            "  %s CPU-Scheduler <processes.csv> <time-quantum>\n"
            "  %s Focus-Mode <num-rounds> <round-duration>\n",
            programName, programName);
}

/* Parses a strictly positive integer. Returns -1 on invalid input. */
static int parse_positive_int(const char *text) {
    char *end = NULL;
    long value = strtol(text, &end, 10);

    if (end == text || *end != '\0' || value <= 0 || value > 1000000) {
        return -1;
    }

    return (int)value;
}

int main(int argc, char *argv[]) {
    if (argc != 4) {
        print_usage(argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "Focus-Mode") == 0) {
        int numOfRounds = parse_positive_int(argv[2]);
        int roundDuration = parse_positive_int(argv[3]);

        if (numOfRounds == -1 || roundDuration == -1) {
            fprintf(stderr, "num-rounds and round-duration must be positive integers\n");
            return 1;
        }

        runFocusMode(numOfRounds, roundDuration);
    } else if (strcmp(argv[1], "CPU-Scheduler") == 0) {
        int timeQuantum = parse_positive_int(argv[3]);

        if (timeQuantum == -1) {
            fprintf(stderr, "time-quantum must be a positive integer\n");
            return 1;
        }

        runCPUScheduler(argv[2], timeQuantum);
    } else {
        print_usage(argv[0]);
        return 1;
    }

    return 0;
}
