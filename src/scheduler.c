#include "scheduler.h"

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>

#define MAX_PROCESSES 1000
#define MAX_LINE_LEN 256
#define MAX_NAME_LEN 50
#define MAX_DESCRIPTION_LEN 100

#define MODE_FCFS 0
#define MODE_SJF 1
#define MODE_PRIORITY 2
#define MODE_RR 3

typedef struct {
    char name[MAX_NAME_LEN + 1];
    char description[MAX_DESCRIPTION_LEN + 1];
    int arrival_time;
    int burst_time;
    int priority;
    int original_index;

    pid_t pid;
    int remaining_time;
    int is_completed;
    int in_queue;
} Process;

typedef struct {
    int items[MAX_PROCESSES];
    int head;
    int tail;
    int size;
} ReadyQueue;

static volatile sig_atomic_t alarm_fired = 0;

static void alarm_handler(int sig) {
    (void)sig;
    alarm_fired = 1;
}

static void install_alarm_handler(void) {
    struct sigaction sa;

    sa.sa_handler = alarm_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGALRM, &sa, NULL) == -1) {
        perror("sigaction");
        exit(1);
    }
}

static void wait_time_units(int seconds) {
    if (seconds <= 0) {
        return;
    }

    sigset_t block_alarm;
    sigset_t old_mask;
    sigset_t wait_mask;

    sigemptyset(&block_alarm);
    sigaddset(&block_alarm, SIGALRM);

    if (sigprocmask(SIG_BLOCK, &block_alarm, &old_mask) == -1) {
        perror("sigprocmask");
        exit(1);
    }

    wait_mask = old_mask;
    sigdelset(&wait_mask, SIGALRM);

    alarm_fired = 0;
    alarm(seconds);

    while (!alarm_fired) {
        sigsuspend(&wait_mask);
    }

    alarm(0);

    if (sigprocmask(SIG_SETMASK, &old_mask, NULL) == -1) {
        perror("sigprocmask");
        exit(1);
    }
}

static int compare_by_arrival(const void *a, const void *b) {
    const Process *p1 = (const Process *)a;
    const Process *p2 = (const Process *)b;

    if (p1->arrival_time < p2->arrival_time) {
        return -1;
    }

    if (p1->arrival_time > p2->arrival_time) {
        return 1;
    }

    if (p1->original_index < p2->original_index) {
        return -1;
    }

    if (p1->original_index > p2->original_index) {
        return 1;
    }

    return 0;
}

static int comes_before_by_arrival(const Process *p1, const Process *p2) {
    if (p1->arrival_time < p2->arrival_time) {
        return 1;
    }

    if (p1->arrival_time > p2->arrival_time) {
        return 0;
    }

    return p1->original_index < p2->original_index;
}

static int get_next_process(Process *procs, int count, int current_time, int mode) {
    int best_idx = -1;

    for (int i = 0; i < count; i++) {
        if (procs[i].arrival_time > current_time || procs[i].is_completed) {
            continue;
        }

        if (best_idx == -1) {
            best_idx = i;
            continue;
        }

        if (mode == MODE_FCFS) {
            if (comes_before_by_arrival(&procs[i], &procs[best_idx])) {
                best_idx = i;
            }
        } else if (mode == MODE_SJF) {
            if (procs[i].burst_time < procs[best_idx].burst_time ||
                (procs[i].burst_time == procs[best_idx].burst_time &&
                 comes_before_by_arrival(&procs[i], &procs[best_idx]))) {
                best_idx = i;
            }
        } else if (mode == MODE_PRIORITY) {
            if (procs[i].priority < procs[best_idx].priority ||
                (procs[i].priority == procs[best_idx].priority &&
                 comes_before_by_arrival(&procs[i], &procs[best_idx]))) {
                best_idx = i;
            }
        }
    }

    return best_idx;
}

static int get_next_rr_cyclic(Process *procs, int count, int current_time, int start_idx) {
    for (int offset = 0; offset < count; offset++) {
        int idx = (start_idx + offset) % count;

        if (!procs[idx].is_completed && procs[idx].arrival_time <= current_time) {
            return idx;
        }
    }

    return -1;
}

static void init_queue(ReadyQueue *queue) {
    queue->head = 0;
    queue->tail = 0;
    queue->size = 0;
}

static int is_queue_empty(const ReadyQueue *queue) {
    return queue->size == 0;
}

static void enqueue(ReadyQueue *queue, int process_idx) {
    if (queue->size >= MAX_PROCESSES) {
        fprintf(stderr, "Round Robin queue overflow\n");
        exit(1);
    }

    queue->items[queue->tail] = process_idx;
    queue->tail = (queue->tail + 1) % MAX_PROCESSES;
    queue->size++;
}

static int dequeue(ReadyQueue *queue) {
    int process_idx = queue->items[queue->head];

    queue->head = (queue->head + 1) % MAX_PROCESSES;
    queue->size--;

    return process_idx;
}

static void enqueue_arrived_processes(Process *procs,
                                      int count,
                                      int current_time,
                                      ReadyQueue *queue,
                                      int excluded_idx) {
    for (int i = 0; i < count; i++) {
        if (i != excluded_idx &&
            procs[i].arrival_time <= current_time &&
            !procs[i].is_completed &&
            !procs[i].in_queue) {
            enqueue(queue, i);
            procs[i].in_queue = 1;
        }
    }
}

static int find_next_arrival(Process *procs, int count, int current_time) {
    int next_arrival = -1;

    for (int i = 0; i < count; i++) {
        if (!procs[i].is_completed && procs[i].arrival_time > current_time) {
            if (next_arrival == -1 || procs[i].arrival_time < next_arrival) {
                next_arrival = procs[i].arrival_time;
            }
        }
    }

    return next_arrival;
}

static void create_child_processes(Process *procs, int count) {
    for (int i = 0; i < count; i++) {
        procs[i].remaining_time = procs[i].burst_time;
        procs[i].is_completed = 0;
        procs[i].in_queue = 0;

        pid_t pid = fork();

        if (pid < 0) {
            perror("fork");
            exit(1);
        }

        if (pid == 0) {
            raise(SIGSTOP);

            while (1) {
                pause();
            }

            _exit(0);
        }

        procs[i].pid = pid;

        int status;
        if (waitpid(pid, &status, WUNTRACED) == -1) {
            perror("waitpid");
            exit(1);
        }
    }
}

static void stop_child(Process *proc) {
    int status;

    if (kill(proc->pid, SIGSTOP) == -1) {
        perror("kill");
        exit(1);
    }

    if (waitpid(proc->pid, &status, WUNTRACED) == -1) {
        perror("waitpid");
        exit(1);
    }
}

static void terminate_child(Process *proc) {
    if (kill(proc->pid, SIGTERM) == -1) {
        perror("kill");
        exit(1);
    }

    if (waitpid(proc->pid, NULL, 0) == -1) {
        perror("waitpid");
        exit(1);
    }
}

static void cleanup_children(Process *procs, int count) {
    for (int i = 0; i < count; i++) {
        if (!procs[i].is_completed && procs[i].pid > 0) {
            kill(procs[i].pid, SIGCONT);
            kill(procs[i].pid, SIGTERM);
            waitpid(procs[i].pid, NULL, 0);
        }
    }
}

static void run_simulation(Process *original_procs,
                           int count,
                           const char *mode_name,
                           int mode,
                           int time_quantum) {
    Process procs[MAX_PROCESSES];
    ReadyQueue rr_queue;
    int current_time = 0;
    int completed_count = 0;
    int rr_next_idx = 0;
    double total_waiting_time = 0.0;

    memcpy(procs, original_procs, count * sizeof(Process));
    init_queue(&rr_queue);
    install_alarm_handler();

    printf("══════════════════════════════════════════════\n");
    printf(">> Scheduler Mode : %s\n", mode_name);
    printf(">> Engine Status  : Initialized\n");
    printf("──────────────────────────────────────────────\n\n");

    create_child_processes(procs, count);

    while (completed_count < count) {
        int selected_idx = -1;
        int run_duration = 0;

        if (mode == MODE_RR) {
            if (time_quantum == 1) {
                selected_idx = get_next_rr_cyclic(procs, count, current_time, rr_next_idx);
            } else {
                enqueue_arrived_processes(procs, count, current_time, &rr_queue, -1);

                if (!is_queue_empty(&rr_queue)) {
                    selected_idx = dequeue(&rr_queue);
                    procs[selected_idx].in_queue = 0;
                }
            }

            if (selected_idx != -1) {
                if (procs[selected_idx].remaining_time > time_quantum) {
                    run_duration = time_quantum;
                } else {
                    run_duration = procs[selected_idx].remaining_time;
                }
            }
        } else {
            selected_idx = get_next_process(procs, count, current_time, mode);

            if (selected_idx != -1) {
                run_duration = procs[selected_idx].remaining_time;
                total_waiting_time += current_time - procs[selected_idx].arrival_time;
            }
        }

        if (selected_idx == -1) {
            int next_arrival = find_next_arrival(procs, count, current_time);

            if (next_arrival == -1) {
                break;
            }

            printf("%d → %d: Idle.\n", current_time, next_arrival);
            fflush(stdout);

            wait_time_units(next_arrival - current_time);
            current_time = next_arrival;
            continue;
        }

        printf("%d → %d: %s Running %s.\n",
               current_time,
               current_time + run_duration,
               procs[selected_idx].name,
               procs[selected_idx].description);
        fflush(stdout);

        if (kill(procs[selected_idx].pid, SIGCONT) == -1) {
            perror("kill");
            cleanup_children(procs, count);
            exit(1);
        }

        wait_time_units(run_duration);

        current_time += run_duration;
        procs[selected_idx].remaining_time -= run_duration;

        if (procs[selected_idx].remaining_time == 0) {
            procs[selected_idx].is_completed = 1;
            completed_count++;
            terminate_child(&procs[selected_idx]);
        } else {
            stop_child(&procs[selected_idx]);

            if (mode == MODE_RR && time_quantum > 1) {
                enqueue_arrived_processes(procs, count, current_time, &rr_queue, selected_idx);
                enqueue(&rr_queue, selected_idx);
                procs[selected_idx].in_queue = 1;
            }
        }

        if (mode == MODE_RR && time_quantum == 1) {
            rr_next_idx = (selected_idx + 1) % count;
        }
    }

    printf("\n──────────────────────────────────────────────\n");
    printf(">> Engine Status  : Completed\n");
    printf(">> Summary        :\n");

    if (mode == MODE_RR) {
        printf("   └─ Total Turnaround Time : %d time units\n\n", current_time);
    } else {
        printf("   └─ Average Waiting Time : %.2f time units\n", total_waiting_time / count);
    }

    printf(">> End of Report\n");
    printf("══════════════════════════════════════════════\n\n");

    cleanup_children(procs, count);
}

void runCPUScheduler(const char *processesCsvFilePath, int timeQuantum) {
    Process processes[MAX_PROCESSES];
    int process_count = 0;

    FILE *file = fopen(processesCsvFilePath, "r");

    if (file == NULL) {
        perror("Error opening CSV file");
        exit(1);
    }

    char line[MAX_LINE_LEN];

    while (fgets(line, sizeof(line), file) != NULL) {
        if (process_count >= MAX_PROCESSES) {
            fprintf(stderr, "Too many processes\n");
            fclose(file);
            exit(1);
        }

        line[strcspn(line, "\r\n")] = '\0';

        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        Process *proc = &processes[process_count];
        memset(proc, 0, sizeof(Process));

        char *token = strtok(line, ",");
        if (token != NULL) {
            strncpy(proc->name, token, MAX_NAME_LEN);
            proc->name[MAX_NAME_LEN] = '\0';
        }

        token = strtok(NULL, ",");
        if (token != NULL) {
            strncpy(proc->description, token, MAX_DESCRIPTION_LEN);
            proc->description[MAX_DESCRIPTION_LEN] = '\0';
        }

        token = strtok(NULL, ",");
        if (token != NULL) {
            proc->arrival_time = atoi(token);
        }

        token = strtok(NULL, ",");
        if (token != NULL) {
            proc->burst_time = atoi(token);
        }

        token = strtok(NULL, ",");
        if (token != NULL) {
            proc->priority = atoi(token);
        }

        proc->original_index = process_count;
        process_count++;
    }

    fclose(file);

    if (process_count == 0) {
        return;
    }

    qsort(processes, process_count, sizeof(Process), compare_by_arrival);

    run_simulation(processes, process_count, "FCFS", MODE_FCFS, timeQuantum);
    run_simulation(processes, process_count, "SJF", MODE_SJF, timeQuantum);
    run_simulation(processes, process_count, "Priority", MODE_PRIORITY, timeQuantum);
    run_simulation(processes, process_count, "Round Robin", MODE_RR, timeQuantum);
}
