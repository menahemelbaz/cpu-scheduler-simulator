#ifndef SCHEDULER_H
#define SCHEDULER_H

/*
 * Runs the CSV workload through FCFS, SJF, Priority and Round Robin in turn.
 * Every process in the CSV is a real child process: the scheduler resumes it
 * with SIGCONT, lets it run for its time slice (timed with SIGALRM), and
 * pauses it again with SIGSTOP. One time unit is one second of wall-clock time.
 */
void runCPUScheduler(const char *processesCsvFilePath, int timeQuantum);

#endif /* SCHEDULER_H */
