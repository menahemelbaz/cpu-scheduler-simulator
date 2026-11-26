#ifndef FOCUS_MODE_H
#define FOCUS_MODE_H

/*
 * Interactive demo of signal masking. During each round, SIGUSR1, SIGUSR2 and
 * SIGALRM are blocked, so the "distractions" the user raises stay pending.
 * When the round ends, pending signals are found with sigpending() and
 * delivered one at a time by unblocking them.
 */
void runFocusMode(int numOfRounds, int duration);

#endif /* FOCUS_MODE_H */
