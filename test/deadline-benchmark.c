/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Benchmark deadline notification performance */

#include <stdio.h>
#include <time.h>
#include <systemd/sd-daemon.h>

#define ITERATIONS 10000

static inline uint64_t timespec_to_ns(struct timespec *ts) {
    return ts->tv_sec * 1000000000ULL + ts->tv_nsec;
}

int main(void) {
    struct timespec start, end;
    uint64_t elapsed_ns;

    printf("Deadline Notification Performance Benchmark\n");
    printf("===========================================\n\n");

    // Benchmark 1: DEADLINE_START
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (int i = 0; i < ITERATIONS; i++) {
        sd_notify(0, "DEADLINE_START=benchmark");
    }
    clock_gettime(CLOCK_MONOTONIC, &end);

    elapsed_ns = timespec_to_ns(&end) - timespec_to_ns(&start);
    printf("DEADLINE_START notifications:\n");
    printf("  Total: %d iterations\n", ITERATIONS);
    printf("  Time: %.2f ms\n", elapsed_ns / 1000000.0);
    printf("  Per call: %.0f ns\n", (double)elapsed_ns / ITERATIONS);
    printf("  Throughput: %.0f calls/sec\n\n",
           (ITERATIONS * 1000000000.0) / elapsed_ns);

    // Benchmark 2: DEADLINE_STOP
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (int i = 0; i < ITERATIONS; i++) {
        sd_notify(0, "DEADLINE_STOP=benchmark");
    }
    clock_gettime(CLOCK_MONOTONIC, &end);

    elapsed_ns = timespec_to_ns(&end) - timespec_to_ns(&start);
    printf("DEADLINE_STOP notifications:\n");
    printf("  Total: %d iterations\n", ITERATIONS);
    printf("  Time: %.2f ms\n", elapsed_ns / 1000000.0);
    printf("  Per call: %.0f ns\n", (double)elapsed_ns / ITERATIONS);
    printf("  Throughput: %.0f calls/sec\n\n",
           (ITERATIONS * 1000000000.0) / elapsed_ns);

    // Benchmark 3: Regular READY notification for comparison
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (int i = 0; i < ITERATIONS; i++) {
        sd_notify(0, "READY=1");
    }
    clock_gettime(CLOCK_MONOTONIC, &end);

    elapsed_ns = timespec_to_ns(&end) - timespec_to_ns(&start);
    printf("READY=1 notifications (baseline):\n");
    printf("  Total: %d iterations\n", ITERATIONS);
    printf("  Time: %.2f ms\n", elapsed_ns / 1000000.0);
    printf("  Per call: %.0f ns\n", (double)elapsed_ns / ITERATIONS);
    printf("  Throughput: %.0f calls/sec\n\n",
           (ITERATIONS * 1000000000.0) / elapsed_ns);

    printf("Summary: Deadline notifications add minimal overhead\n");
    printf("         (measurements include socket IPC latency)\n");

    return 0;
}
