# CPU Scheduler Simulator

A CPU scheduling simulator in C that schedules **real Linux processes**. It does not just compute a Gantt chart on paper. Every job in the workload is forked as a child process, and the scheduler controls it with signals: `SIGCONT` to resume it, `SIGSTOP` to preempt it, `SIGTERM` when it finishes. Time slices are measured with `alarm()` + `sigsuspend()`.

The same workload is run through four classic algorithms in turn:

| Algorithm | Type | Tie-break |
|---|---|---|
| **FCFS** (First-Come, First-Served) | non-preemptive | arrival time, then file order |
| **SJF** (Shortest Job First) | non-preemptive | arrival time, then file order |
| **Priority** (lower number = higher priority) | non-preemptive | arrival time, then file order |
| **Round Robin** | preemptive, configurable time quantum | FIFO ready queue |

The project also includes **Focus Mode**, a small interactive demo of signal masking (`sigprocmask`, `sigpending`, deferred delivery).

## Build & run

Requires Linux (or WSL) and a C11 compiler.

```bash
make
./scheduler CPU-Scheduler examples/web_server.csv 2
```

Arguments: `CPU-Scheduler <processes.csv> <time-quantum>`. The quantum applies only to Round Robin.

> **Note:** the simulation runs in real time, where **1 time unit = 1 second**, so a workload with a total burst of 13 takes about 13 s per algorithm.

### Input format

One process per line; lines starting with `#` are ignored.

```csv
# name,description,arrival,burst,priority
W1,Accept TLS Handshake,0,2,3
W2,Render Dashboard Page,1,5,2
W3,Write Access Log,2,1,4
W4,Serve Static Asset,3,2,1
W5,Run Cache Warmup,9,3,5
```

### Sample output (excerpt)

```
══════════════════════════════════════════════
>> Scheduler Mode : SJF
>> Engine Status  : Initialized
──────────────────────────────────────────────

0 → 2: W1 Running Accept TLS Handshake.
2 → 3: W3 Running Write Access Log.
3 → 5: W4 Running Serve Static Asset.
5 → 10: W2 Running Render Dashboard Page.
10 → 13: W5 Running Run Cache Warmup.

──────────────────────────────────────────────
>> Engine Status  : Completed
>> Summary        :
   └─ Average Waiting Time : 1.00 time units
```

The non-preemptive algorithms report the **average waiting time**. Round Robin reports the time at which the last process completes. When no process has arrived yet, the CPU is reported as `Idle` until the next arrival.

## How it works

```
             fork() ×N, each child raise(SIGSTOP)s itself
                              │
                              ▼
   ┌──────────── scheduler loop (parent) ───────────────┐
   │ pick next process (FCFS / SJF / Priority / RR)     │
   │ kill(pid, SIGCONT)            ── child runs        │
   │ alarm(slice); sigsuspend()    ── wait for SIGALRM  │
   │ finished? kill(SIGTERM) + waitpid                  │
   │ otherwise kill(SIGSTOP) + waitpid(WUNTRACED)       │
   └────────────────────────────────────────────────────┘
```

Implementation details worth noting:

- **Race-free timing.** `SIGALRM` is blocked before `alarm()` is armed and unblocked atomically inside `sigsuspend()`, so the alarm can't fire in the window between arming it and waiting.
- **Synchronous state changes.** After every `SIGSTOP`, the parent waits with `waitpid(..., WUNTRACED)`, so it never assumes a child stopped before the kernel confirms it.
- **Round Robin queue semantics.** Processes that arrive during a time slice are enqueued *before* the preempted process goes back to the tail, matching the textbook convention. With a quantum of 1, the scheduler cycles through ready processes in order.
- **Cleanup.** Children are reaped after every run, so no zombie or stopped processes are left behind.

### Focus Mode

```bash
./scheduler Focus-Mode <num-rounds> <round-duration>
```

During a round, `SIGUSR1`, `SIGUSR2` and `SIGALRM` are blocked. The "distractions" you trigger (by typing 1/2/3) are raised but stay **pending**. At the end of the round, the program checks `sigpending()` and unblocks each pending signal individually so its handler runs. The handlers use only async-signal-safe `write()`.

## Tests

```bash
make test
```

The workloads in `examples/` run in parallel and are compared with the expected outputs in `tests/expected/` (named `<workload>_q<quantum>.txt`). The expected outputs were checked by hand against the algorithm definitions. One of them includes an idle gap, and they cover several quantum values.

## Project structure

```
├── src/
│   ├── main.c          # CLI parsing and argument validation
│   ├── scheduler.c/.h  # process creation, scheduling policies, signal-based timing
│   └── focus_mode.c/.h # signal-masking demo
├── examples/           # sample workloads
├── tests/              # regression runner + expected outputs
└── Makefile
```

---

Originally written as part of an Operating Systems course (B.Sc. Computer Science, Bar-Ilan University, 2026).
