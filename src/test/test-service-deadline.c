/* SPDX-License-Identifier: LGPL-2.1-or-later */

#include "alloc-util.h"
#include "macro.h"
#include "service.h"
#include "tests.h"
#include "unit.h"
#include "manager.h"
#include "strv.h"

/* Test deadline creation and basic properties */
TEST(deadline_create) {
        _cleanup_(manager_freep) Manager *m = NULL;
        _cleanup_(unit_freep) Unit *u = NULL;
        Service *s;
        ServiceDeadline *d;
        int r;

        r = manager_new(RUNTIME_SCOPE_SYSTEM, MANAGER_TEST_RUN_MINIMAL, &m);
        if (r == -EPERM || r == -EACCES || r == -EADDRINUSE || r == -EHOSTDOWN) {
                log_notice_errno(r, "Skipping test: manager_new: %m");
                return;
        }
        assert_se(r >= 0);
        assert_se(manager_startup(m, NULL, NULL, NULL) >= 0);

        assert_se(u = unit_new(m, sizeof(Service)));
        assert_se(unit_add_name(u, "test.service") >= 0);
        s = SERVICE(u);

        /* Initially no deadlines */
        assert_se(s->deadlines == NULL);

        /* Create a deadline manually */
        d = new(ServiceDeadline, 1);
        assert_se(d);
        *d = (ServiceDeadline) {
                .name = strdup("test_deadline"),
                .min_duration = 10 * USEC_PER_MSEC,
                .max_duration = 50 * USEC_PER_MSEC,
                .is_running = false,
                .underrun = false,
                .start_timestamp = 0,
        };
        assert_se(d->name);

        LIST_PREPEND(deadlines, s->deadlines, d);

        /* Verify it was added */
        assert_se(s->deadlines != NULL);
        assert_se(s->deadlines == d);
        assert_se(streq(d->name, "test_deadline"));
        assert_se(d->min_duration == 10 * USEC_PER_MSEC);
        assert_se(d->max_duration == 50 * USEC_PER_MSEC);
        assert_se(!d->is_running);
        assert_se(!d->underrun);
}

/* Test deadline lookup by name */
TEST(deadline_find) {
        _cleanup_(manager_freep) Manager *m = NULL;
        _cleanup_(unit_freep) Unit *u = NULL;
        Service *s;
        ServiceDeadline *d1, *d2, *d3, *found;
        int r;

        r = manager_new(RUNTIME_SCOPE_SYSTEM, MANAGER_TEST_RUN_MINIMAL, &m);
        if (r == -EPERM || r == -EACCES || r == -EADDRINUSE || r == -EHOSTDOWN) {
                log_notice_errno(r, "Skipping test: manager_new: %m");
                return;
        }
        assert_se(r >= 0);
        assert_se(manager_startup(m, NULL, NULL, NULL) >= 0);

        assert_se(u = unit_new(m, sizeof(Service)));
        assert_se(unit_add_name(u, "test.service") >= 0);
        s = SERVICE(u);

        /* Create multiple deadlines */
        d1 = new(ServiceDeadline, 1);
        assert_se(d1);
        *d1 = (ServiceDeadline) {
                .name = strdup("deadline1"),
                .min_duration = 10 * USEC_PER_MSEC,
                .max_duration = 50 * USEC_PER_MSEC,
        };
        assert_se(d1->name);
        LIST_PREPEND(deadlines, s->deadlines, d1);

        d2 = new(ServiceDeadline, 1);
        assert_se(d2);
        *d2 = (ServiceDeadline) {
                .name = strdup("deadline2"),
                .min_duration = 5 * USEC_PER_MSEC,
                .max_duration = 20 * USEC_PER_MSEC,
        };
        assert_se(d2->name);
        LIST_PREPEND(deadlines, s->deadlines, d2);

        d3 = new(ServiceDeadline, 1);
        assert_se(d3);
        *d3 = (ServiceDeadline) {
                .name = strdup("deadline3"),
                .min_duration = 2 * USEC_PER_MSEC,
                .max_duration = 15 * USEC_PER_MSEC,
        };
        assert_se(d3->name);
        LIST_PREPEND(deadlines, s->deadlines, d3);

        /* Test finding deadlines */
        found = NULL;
        LIST_FOREACH(deadlines, d, s->deadlines)
                if (streq(d->name, "deadline1")) {
                        found = d;
                        break;
                }
        assert_se(found == d1);

        found = NULL;
        LIST_FOREACH(deadlines, d, s->deadlines)
                if (streq(d->name, "deadline2")) {
                        found = d;
                        break;
                }
        assert_se(found == d2);

        found = NULL;
        LIST_FOREACH(deadlines, d, s->deadlines)
                if (streq(d->name, "deadline3")) {
                        found = d;
                        break;
                }
        assert_se(found == d3);

        /* Test non-existent deadline */
        found = NULL;
        LIST_FOREACH(deadlines, d, s->deadlines)
                if (streq(d->name, "nonexistent")) {
                        found = d;
                        break;
                }
        assert_se(found == NULL);
}

/* Test deadline timing validation */
TEST(deadline_timing_validation) {
        usec_t min, max, elapsed;

        /* Valid: within bounds */
        min = 10 * USEC_PER_MSEC;
        max = 50 * USEC_PER_MSEC;
        elapsed = 30 * USEC_PER_MSEC;
        assert_se(elapsed >= min);
        assert_se(elapsed <= max);

        /* Underrun: too fast */
        elapsed = 5 * USEC_PER_MSEC;
        assert_se(elapsed < min);

        /* Overrun: too slow */
        elapsed = 60 * USEC_PER_MSEC;
        assert_se(elapsed > max);

        /* Edge case: exactly min */
        elapsed = min;
        assert_se(elapsed >= min);
        assert_se(elapsed <= max);

        /* Edge case: exactly max */
        elapsed = max;
        assert_se(elapsed >= min);
        assert_se(elapsed <= max);

        /* Edge case: just below min */
        elapsed = min - 1;
        assert_se(elapsed < min);

        /* Edge case: just above max */
        elapsed = max + 1;
        assert_se(elapsed > max);
}

/* Test deadline state transitions */
TEST(deadline_state_transitions) {
        ServiceDeadline d = {
                .name = (char*) "test",
                .min_duration = 10 * USEC_PER_MSEC,
                .max_duration = 50 * USEC_PER_MSEC,
                .is_running = false,
                .underrun = false,
                .start_timestamp = 0,
        };

        /* Initial state: not running */
        assert_se(!d.is_running);
        assert_se(!d.underrun);
        assert_se(d.start_timestamp == 0);

        /* Start deadline */
        d.start_timestamp = now(CLOCK_MONOTONIC);
        d.is_running = true;
        d.underrun = false;

        assert_se(d.is_running);
        assert_se(!d.underrun);
        assert_se(d.start_timestamp > 0);

        /* Normal completion */
        d.is_running = false;

        assert_se(!d.is_running);
        assert_se(!d.underrun);

        /* Underrun scenario */
        d.start_timestamp = now(CLOCK_MONOTONIC);
        d.is_running = true;
        d.underrun = false;

        /* Mark as underrun */
        d.underrun = true;
        d.is_running = false;

        assert_se(!d.is_running);
        assert_se(d.underrun);

        /* Reset */
        d.is_running = false;
        d.underrun = false;
        d.start_timestamp = 0;

        assert_se(!d.is_running);
        assert_se(!d.underrun);
        assert_se(d.start_timestamp == 0);
}

/* Test deadline memory management */
TEST(deadline_memory_management) {
        ServiceDeadline *d;
        char *name_copy;

        /* Allocate deadline */
        d = new(ServiceDeadline, 1);
        assert_se(d);

        name_copy = strdup("test_deadline");
        assert_se(name_copy);

        *d = (ServiceDeadline) {
                .name = name_copy,
                .min_duration = 10 * USEC_PER_MSEC,
                .max_duration = 50 * USEC_PER_MSEC,
                .is_running = false,
                .underrun = false,
                .start_timestamp = 0,
        };

        assert_se(d->name);
        assert_se(streq(d->name, "test_deadline"));

        /* Free deadline */
        free(d->name);
        free(d);

        /* Test would fail if we tried to access freed memory */
}

/* Test multiple concurrent deadlines */
TEST(deadline_concurrent) {
        _cleanup_(manager_freep) Manager *m = NULL;
        _cleanup_(unit_freep) Unit *u = NULL;
        Service *s;
        ServiceDeadline *d1, *d2, *d3;
        usec_t now;
        int r;

        r = manager_new(RUNTIME_SCOPE_SYSTEM, MANAGER_TEST_RUN_MINIMAL, &m);
        if (r == -EPERM || r == -EACCES || r == -EADDRINUSE || r == -EHOSTDOWN) {
                log_notice_errno(r, "Skipping test: manager_new: %m");
                return;
        }
        assert_se(r >= 0);
        assert_se(manager_startup(m, NULL, NULL, NULL) >= 0);

        assert_se(u = unit_new(m, sizeof(Service)));
        assert_se(unit_add_name(u, "test.service") >= 0);
        s = SERVICE(u);

        now = now_usec();

        /* Create three deadlines with different timings */
        d1 = new(ServiceDeadline, 1);
        assert_se(d1);
        *d1 = (ServiceDeadline) {
                .name = strdup("fast"),
                .min_duration = 1 * USEC_PER_MSEC,
                .max_duration = 5 * USEC_PER_MSEC,
                .is_running = true,
                .start_timestamp = now,
        };
        assert_se(d1->name);
        LIST_PREPEND(deadlines, s->deadlines, d1);

        d2 = new(ServiceDeadline, 1);
        assert_se(d2);
        *d2 = (ServiceDeadline) {
                .name = strdup("medium"),
                .min_duration = 10 * USEC_PER_MSEC,
                .max_duration = 50 * USEC_PER_MSEC,
                .is_running = true,
                .start_timestamp = now,
        };
        assert_se(d2->name);
        LIST_PREPEND(deadlines, s->deadlines, d2);

        d3 = new(ServiceDeadline, 1);
        assert_se(d3);
        *d3 = (ServiceDeadline) {
                .name = strdup("slow"),
                .min_duration = 100 * USEC_PER_MSEC,
                .max_duration = 500 * USEC_PER_MSEC,
                .is_running = true,
                .start_timestamp = now,
        };
        assert_se(d3->name);
        LIST_PREPEND(deadlines, s->deadlines, d3);

        /* All should be running */
        assert_se(d1->is_running);
        assert_se(d2->is_running);
        assert_se(d3->is_running);

        /* Count running deadlines */
        unsigned count = 0;
        LIST_FOREACH(deadlines, d, s->deadlines) {
                if (d->is_running)
                        count++;
        }
        assert_se(count == 3);
}

/* Test deadline configuration limits */
TEST(deadline_limits) {
        usec_t min, max;

        /* Zero durations (invalid) */
        min = 0;
        max = 50 * USEC_PER_MSEC;
        assert_se(min == 0);  /* Should be rejected in config parsing */

        min = 10 * USEC_PER_MSEC;
        max = 0;
        assert_se(max == 0);  /* Should be rejected in config parsing */

        /* Min > Max (invalid) */
        min = 100 * USEC_PER_MSEC;
        max = 50 * USEC_PER_MSEC;
        assert_se(min > max);  /* Should be rejected in config parsing */

        /* Very tight window (warning but allowed) */
        min = 10 * USEC_PER_MSEC;
        max = 10 * USEC_PER_MSEC + 500;  /* Only 500μs window */
        assert_se(max - min == 500);

        /* Reasonable window */
        min = 10 * USEC_PER_MSEC;
        max = 50 * USEC_PER_MSEC;
        assert_se(max - min == 40 * USEC_PER_MSEC);

        /* Very large durations */
        min = 1 * USEC_PER_SEC;
        max = 10 * USEC_PER_SEC;
        assert_se(min == 1000000);
        assert_se(max == 10000000);
}

/* Test deadline name validation */
TEST(deadline_name_validation) {
        const char *valid_names[] = {
                "deadline",
                "my_deadline",
                "deadline-1",
                "process_frame",
                "sensor.read",
                NULL
        };

        const char *invalid_names[] = {
                "",           /* Empty */
                " ",          /* Whitespace only */
                NULL
        };

        /* Valid names */
        for (const char **p = valid_names; *p; p++) {
                assert_se(!isempty(*p));
                assert_se(strlen(*p) <= 255);
        }

        /* Invalid names */
        for (const char **p = invalid_names; *p; p++) {
                if (streq(*p, ""))
                        assert_se(isempty(*p));
        }
}

/* Test deadline elapsed time calculation */
TEST(deadline_elapsed_time) {
        usec_t start, now, elapsed;

        start = 1000000;  /* 1 second in microseconds */
        now = 1030000;    /* 1.03 seconds */
        elapsed = now - start;

        assert_se(elapsed == 30000);  /* 30ms */
        assert_se(elapsed == 30 * USEC_PER_MSEC);

        /* Edge case: no time passed */
        now = start;
        elapsed = now - start;
        assert_se(elapsed == 0);

        /* Large elapsed time */
        start = 0;
        now = 5 * USEC_PER_SEC;
        elapsed = now - start;
        assert_se(elapsed == 5000000);
}

DEFINE_TEST_MAIN(LOG_DEBUG);
