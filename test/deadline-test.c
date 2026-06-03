/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Deadline Monitoring Test Application
 *
 * Demonstrates usage of systemd deadline monitoring via sd_notify().
 * Compile: gcc -o deadline-test deadline-test.c -lsystemd
 *
 * Usage:
 *   ./deadline-test [options]
 *
 * Options:
 *   --mode=normal     - Normal operation within deadlines (default)
 *   --mode=overrun    - Trigger overrun violations (too slow)
 *   --mode=underrun   - Trigger underrun violations (too fast)
 *   --duration=<ms>   - Override work duration in milliseconds
 */

#include <systemd/sd-daemon.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include <stdbool.h>
#include <time.h>
#include <getopt.h>

static volatile sig_atomic_t keep_running = 1;

void signal_handler(int signum) {
        (void)signum;
        keep_running = 0;
}

typedef enum {
        MODE_NORMAL,
        MODE_OVERRUN,
        MODE_UNDERRUN,
} TestMode;

void msleep(unsigned int ms) {
        struct timespec ts;
        ts.tv_sec = ms / 1000;
        ts.tv_nsec = (ms % 1000) * 1000000L;
        nanosleep(&ts, NULL);
}

int main(int argc, char *argv[]) {
        TestMode mode = MODE_NORMAL;
        int duration_ms = -1; /* Auto-select based on mode */
        int iteration = 0;

        /* Parse command line arguments */
        static struct option long_options[] = {
                {"mode",     required_argument, 0, 'm'},
                {"duration", required_argument, 0, 'd'},
                {"help",     no_argument,       0, 'h'},
                {0, 0, 0, 0}
        };

        int c;
        while ((c = getopt_long(argc, argv, "m:d:h", long_options, NULL)) != -1) {
                switch (c) {
                case 'm':
                        if (strcmp(optarg, "normal") == 0)
                                mode = MODE_NORMAL;
                        else if (strcmp(optarg, "overrun") == 0)
                                mode = MODE_OVERRUN;
                        else if (strcmp(optarg, "underrun") == 0)
                                mode = MODE_UNDERRUN;
                        else {
                                fprintf(stderr, "Unknown mode: %s\n", optarg);
                                return 1;
                        }
                        break;
                case 'd':
                        duration_ms = atoi(optarg);
                        break;
                case 'h':
                        printf("Usage: %s [--mode=normal|overrun|underrun] [--duration=<ms>]\n", argv[0]);
                        return 0;
                default:
                        return 1;
                }
        }

        /* Set up signal handlers */
        signal(SIGTERM, signal_handler);
        signal(SIGINT, signal_handler);

        /* Notify systemd we're ready */
        sd_notify(0, "READY=1");
        printf("Deadline test service started (mode: %s)\n",
               mode == MODE_NORMAL ? "normal" :
               mode == MODE_OVERRUN ? "overrun" : "underrun");

        /* Main loop - simulate work with different deadlines */
        while (keep_running) {
                iteration++;

                /* Test 1: process_frame deadline (10ms - 50ms) */
                {
                        int work_ms;
                        if (duration_ms >= 0) {
                                work_ms = duration_ms;
                        } else {
                                switch (mode) {
                                case MODE_NORMAL:
                                        work_ms = 30; /* Within [10ms, 50ms] */
                                        break;
                                case MODE_OVERRUN:
                                        work_ms = 60; /* Exceeds 50ms max */
                                        break;
                                case MODE_UNDERRUN:
                                        work_ms = 5;  /* Below 10ms min */
                                        break;
                                }
                        }

                        sd_notify(0, "DEADLINE_START=process_frame");
                        printf("[%d] Processing frame (will take %dms)...\n", iteration, work_ms);
                        msleep(work_ms);
                        sd_notify(0, "DEADLINE_STOP=process_frame");
                }

                /* Idle time between operations */
                msleep(100);

                /* Test 2: data_pipeline deadline (5ms - 20ms) */
                if (iteration % 2 == 0) {
                        int work_ms = mode == MODE_NORMAL ? 12 :
                                     mode == MODE_OVERRUN ? 25 : 3;

                        sd_notify(0, "DEADLINE_START=data_pipeline");
                        printf("[%d] Running data pipeline (will take %dms)...\n", iteration, work_ms);
                        msleep(work_ms);
                        sd_notify(0, "DEADLINE_STOP=data_pipeline");

                        msleep(100);
                }

                /* Test 3: sensor_read deadline (2ms - 15ms) */
                if (iteration % 3 == 0) {
                        int work_ms = mode == MODE_NORMAL ? 8 :
                                     mode == MODE_OVERRUN ? 18 : 1;

                        sd_notify(0, "DEADLINE_START=sensor_read");
                        printf("[%d] Reading sensor (will take %dms)...\n", iteration, work_ms);
                        msleep(work_ms);
                        sd_notify(0, "DEADLINE_STOP=sensor_read");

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
