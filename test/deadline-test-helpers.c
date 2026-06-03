/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Deadline Monitoring Test Application (Using Helper Functions)
 *
 * Demonstrates usage of systemd deadline monitoring helper functions.
 * Compile: gcc -o deadline-test-helpers deadline-test-helpers.c -lsystemd
 *
 * This version uses the sd_notify_deadline_*() helper functions instead
 * of manually formatting sd_notify() messages.
 */

#include <systemd/sd-daemon.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include <time.h>

static volatile sig_atomic_t keep_running = 1;

void signal_handler(int signum) {
        (void)signum;
        keep_running = 0;
}

void msleep(unsigned int ms) {
        struct timespec ts;
        ts.tv_sec = ms / 1000;
        ts.tv_nsec = (ms % 1000) * 1000000L;
        nanosleep(&ts, NULL);
}

int main(void) {
        int iteration = 0;

        /* Set up signal handlers */
        signal(SIGTERM, signal_handler);
        signal(SIGINT, signal_handler);

        /* Notify systemd we're ready */
        sd_notify(0, "READY=1");
        printf("Deadline test service started (using helper functions)\n");

        /* Main loop - demonstrate helper function usage */
        while (keep_running) {
                iteration++;

                /* Example 1: Using simple helper with unit file configuration */
                printf("[%d] Processing frame using sd_notify_deadline_start()...\n", iteration);
                sd_notify_deadline_start("process_frame");
                msleep(30); /* 30ms - within configured [10ms, 50ms] */
                sd_notify_deadline_stop("process_frame");

                msleep(100);

                /* Example 2: Using helper with inline timing constraints */
                if (iteration % 2 == 0) {
                        printf("[%d] Running pipeline using sd_notify_deadline_start_usec()...\n", iteration);
                        /* Specify min=5ms, max=20ms inline */
                        sd_notify_deadline_start_usec("data_pipeline", 5000, 20000);
                        msleep(12);
                        sd_notify_deadline_stop("data_pipeline");

                        msleep(100);
                }

                /* Send traditional watchdog ping */
                sd_notify(0, "WATCHDOG=1");

                /* Update status */
                char status[128];
                snprintf(status, sizeof(status), "STATUS=Iteration %d completed", iteration);
                sd_notify(0, status);
        }

        /* Clean shutdown */
        sd_notify(0, "STOPPING=1\nSTATUS=Shutting down...");
        printf("Deadline test service stopping gracefully\n");

        return 0;
}
