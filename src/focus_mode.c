#include "focus_mode.h"

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <signal.h>
#include <unistd.h>

static void handle_email(int sig) {
    (void)sig;
    const char msg[] = "[Outcome:] Your inbox can wait - you answered it after the session.\n";
    ssize_t written = write(STDOUT_FILENO, msg, sizeof(msg) - 1);
    (void)written; /* nothing safe to do on failure inside a handler */
}

static void handle_reminder(int sig) {
    (void)sig;
    const char msg[] = "[Outcome:] You picked it up just in time.\n";
    ssize_t written = write(STDOUT_FILENO, msg, sizeof(msg) - 1);
    (void)written; /* nothing safe to do on failure inside a handler */
}

static void handle_doorbell(int sig) {
    (void)sig;
    const char msg[] = "[Outcome:] Food delivery is here.\n";
    ssize_t written = write(STDOUT_FILENO, msg, sizeof(msg) - 1);
    (void)written; /* nothing safe to do on failure inside a handler */
}

static void register_focus_signal(int signum, void (*handler)(int)) {
    struct sigaction sa;
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(signum, &sa, NULL);
}

static void unblock_and_handle_signal(int signum) {
    sigset_t one_signal;
    sigemptyset(&one_signal);
    sigaddset(&one_signal, signum);
    sigprocmask(SIG_UNBLOCK, &one_signal, NULL);
}

void runFocusMode(int numOfRounds, int duration) {
    sigset_t focus_mask, pending_mask;

    register_focus_signal(SIGUSR1, handle_email);
    register_focus_signal(SIGUSR2, handle_reminder);
    register_focus_signal(SIGALRM, handle_doorbell);

    sigemptyset(&focus_mask);
    sigaddset(&focus_mask, SIGUSR1);
    sigaddset(&focus_mask, SIGUSR2);
    sigaddset(&focus_mask, SIGALRM);

    printf("Entering Focus Mode. All distractions are blocked.\n");

    for (int round = 1; round <= numOfRounds; round++) {
        printf("══════════════════════════════════════════════\n");
        printf("                Focus Round %d                \n", round);
        printf("──────────────────────────────────────────────\n\n");

        sigprocmask(SIG_BLOCK, &focus_mask, NULL);

        for (int i = 0; i < duration; i++) {
            char input[10];

            printf("Simulate a distraction:\n");
            printf("  1 = Email notification\n");
            printf("  2 = Reminder to pick up delivery\n");
            printf("  3 = Doorbell Ringing\n");
            printf("  q = Quit\n");
            printf(">> ");

            if (fgets(input, sizeof(input), stdin) != NULL) {
                if (input[0] == '1') {
                    raise(SIGUSR1);
                } else if (input[0] == '2') {
                    raise(SIGUSR2);
                } else if (input[0] == '3') {
                    raise(SIGALRM);
                } else if (input[0] == 'q') {
                    break;
                }
            }

            if (i < duration - 1) {
                printf("\n");
            }
        }

        printf("──────────────────────────────────────────────\n");
        printf("        Checking pending distractions...      \n");
        printf("──────────────────────────────────────────────\n");

        sigpending(&pending_mask);
        int distractions_handled = 0;

        if (sigismember(&pending_mask, SIGUSR1)) {
            printf(" - Email notification is waiting.\n");
            fflush(stdout);
            unblock_and_handle_signal(SIGUSR1);
            distractions_handled++;
        }

        if (sigismember(&pending_mask, SIGUSR2)) {
            printf(" - You have a reminder to pick up your delivery.\n");
            fflush(stdout);
            unblock_and_handle_signal(SIGUSR2);
            distractions_handled++;
        }

        if (sigismember(&pending_mask, SIGALRM)) {
            printf(" - The doorbell is ringing.\n");
            fflush(stdout);
            unblock_and_handle_signal(SIGALRM);
            distractions_handled++;
        }

        if (distractions_handled == 0) {
            printf("No distractions reached you this round.\n");
        }

        printf("──────────────────────────────────────────────\n");
        printf("             Back to Focus Mode.              \n");
        printf("══════════════════════════════════════════════\n");

        if (round == numOfRounds) {
            printf("\n");
        }
    }

    sigprocmask(SIG_UNBLOCK, &focus_mask, NULL);
    printf("Focus Mode complete. All distractions are now unblocked.\n");
}
