/* SPDX-License-Identifier: LGPL-2.1-or-later */

#include "conf-parser.h"
#include "load-fragment.h"
#include "macro.h"
#include "service.h"
#include "tests.h"
#include "unit.h"
#include "manager.h"

/* Test parsing valid deadline configurations */
TEST(parse_deadline_valid) {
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

        /* Parse: "process_frame 10ms 50ms" */
        r = config_parse_deadline(
                "test.service",
                "test.conf",
                1,
                "Service",
                0,
                "Deadline",
                0,
                "process_frame 10ms 50ms",
                &s->deadlines,
                s);
        assert_se(r >= 0);

        /* Verify deadline was created */
        assert_se(s->deadlines != NULL);
        d = s->deadlines;
        assert_se(d);
        assert_se(streq(d->name, "process_frame"));
        assert_se(d->min_duration == 10 * USEC_PER_MSEC);
        assert_se(d->max_duration == 50 * USEC_PER_MSEC);
        assert_se(!d->is_running);
}

/* Test parsing multiple deadlines */
TEST(parse_deadline_multiple) {
        _cleanup_(manager_freep) Manager *m = NULL;
        _cleanup_(unit_freep) Unit *u = NULL;
        Service *s;
        ServiceDeadline *d;
        unsigned count;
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

        /* Parse first deadline */
        r = config_parse_deadline(
                "test.service", "test.conf", 1, "Service", 0, "Deadline", 0,
                "deadline1 10ms 50ms",
                &s->deadlines, s);
        assert_se(r >= 0);

        /* Parse second deadline */
        r = config_parse_deadline(
                "test.service", "test.conf", 2, "Service", 0, "Deadline", 0,
                "deadline2 5ms 20ms",
                &s->deadlines, s);
        assert_se(r >= 0);

        /* Parse third deadline */
        r = config_parse_deadline(
                "test.service", "test.conf", 3, "Service", 0, "Deadline", 0,
                "deadline3 2ms 15ms",
                &s->deadlines, s);
        assert_se(r >= 0);

        /* Count deadlines */
        count = 0;
        LIST_FOREACH(deadlines, iter, s->deadlines)
                count++;
        assert_se(count == 3);

        /* Verify we can find each one */
        bool found1 = false, found2 = false, found3 = false;
        LIST_FOREACH(deadlines, d, s->deadlines) {
                if (streq(d->name, "deadline1")) {
                        found1 = true;
                        assert_se(d->min_duration == 10 * USEC_PER_MSEC);
                        assert_se(d->max_duration == 50 * USEC_PER_MSEC);
                } else if (streq(d->name, "deadline2")) {
                        found2 = true;
                        assert_se(d->min_duration == 5 * USEC_PER_MSEC);
                        assert_se(d->max_duration == 20 * USEC_PER_MSEC);
                } else if (streq(d->name, "deadline3")) {
                        found3 = true;
                        assert_se(d->min_duration == 2 * USEC_PER_MSEC);
                        assert_se(d->max_duration == 15 * USEC_PER_MSEC);
                }
        }
        assert_se(found1 && found2 && found3);
}

/* Test parsing deadline with different time units */
TEST(parse_deadline_time_units) {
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

        /* Test microseconds */
        r = config_parse_deadline(
                "test.service", "test.conf", 1, "Service", 0, "Deadline", 0,
                "test_us 100us 500us",
                &s->deadlines, s);
        assert_se(r >= 0);
        d = s->deadlines;
        assert_se(d);
        assert_se(d->min_duration == 100);
        assert_se(d->max_duration == 500);

        /* Clean up for next test */
        while (s->deadlines) {
                d = s->deadlines;
                LIST_REMOVE(deadlines, s->deadlines, d);
                free(d->name);
                free(d);
        }

        /* Test milliseconds */
        r = config_parse_deadline(
                "test.service", "test.conf", 2, "Service", 0, "Deadline", 0,
                "test_ms 10ms 50ms",
                &s->deadlines, s);
        assert_se(r >= 0);
        d = s->deadlines;
        assert_se(d);
        assert_se(d->min_duration == 10000);
        assert_se(d->max_duration == 50000);

        /* Clean up for next test */
        while (s->deadlines) {
                d = s->deadlines;
                LIST_REMOVE(deadlines, s->deadlines, d);
                free(d->name);
                free(d);
        }

        /* Test seconds */
        r = config_parse_deadline(
                "test.service", "test.conf", 3, "Service", 0, "Deadline", 0,
                "test_s 1s 5s",
                &s->deadlines, s);
        assert_se(r >= 0);
        d = s->deadlines;
        assert_se(d);
        assert_se(d->min_duration == 1000000);
        assert_se(d->max_duration == 5000000);
}

/* Test updating existing deadline */
TEST(parse_deadline_update) {
        _cleanup_(manager_freep) Manager *m = NULL;
        _cleanup_(unit_freep) Unit *u = NULL;
        Service *s;
        ServiceDeadline *d;
        unsigned count;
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

        /* Create initial deadline */
        r = config_parse_deadline(
                "test.service", "test.conf", 1, "Service", 0, "Deadline", 0,
                "my_deadline 10ms 50ms",
                &s->deadlines, s);
        assert_se(r >= 0);

        d = s->deadlines;
        assert_se(d);
        assert_se(d->min_duration == 10 * USEC_PER_MSEC);
        assert_se(d->max_duration == 50 * USEC_PER_MSEC);

        /* Update same deadline with new values */
        r = config_parse_deadline(
                "test.service", "test.conf", 2, "Service", 0, "Deadline", 0,
                "my_deadline 20ms 100ms",
                &s->deadlines, s);
        assert_se(r >= 0);

        /* Should still have only one deadline */
        count = 0;
        LIST_FOREACH(deadlines, iter, s->deadlines)
                count++;
        assert_se(count == 1);

        /* Values should be updated */
        d = s->deadlines;
        assert_se(d);
        assert_se(streq(d->name, "my_deadline"));
        assert_se(d->min_duration == 20 * USEC_PER_MSEC);
        assert_se(d->max_duration == 100 * USEC_PER_MSEC);
}

/* Test invalid deadline configurations */
TEST(parse_deadline_invalid) {
        _cleanup_(manager_freep) Manager *m = NULL;
        _cleanup_(unit_freep) Unit *u = NULL;
        Service *s;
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

        /* Empty deadline name */
        r = config_parse_deadline(
                "test.service", "test.conf", 1, "Service", 0, "Deadline", 0,
                " 10ms 50ms",
                &s->deadlines, s);
        /* Should return 0 (ignored) but not create deadline */
        assert_se(r >= 0);
        assert_se(s->deadlines == NULL);

        /* Min > Max */
        r = config_parse_deadline(
                "test.service", "test.conf", 2, "Service", 0, "Deadline", 0,
                "bad_deadline 100ms 50ms",
                &s->deadlines, s);
        /* Should return 0 (ignored) */
        assert_se(r >= 0);
        assert_se(s->deadlines == NULL);

        /* Invalid time format */
        r = config_parse_deadline(
                "test.service", "test.conf", 3, "Service", 0, "Deadline", 0,
                "bad_deadline invalid 50ms",
                &s->deadlines, s);
        /* Should return 0 (ignored) */
        assert_se(r >= 0);
        assert_se(s->deadlines == NULL);

        /* Missing max duration */
        r = config_parse_deadline(
                "test.service", "test.conf", 4, "Service", 0, "Deadline", 0,
                "bad_deadline 10ms",
                &s->deadlines, s);
        /* Should return 0 (ignored) */
        assert_se(r >= 0);
        assert_se(s->deadlines == NULL);
}

/* Test edge cases */
TEST(parse_deadline_edge_cases) {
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

        /* Min == Max (valid, no window) */
        r = config_parse_deadline(
                "test.service", "test.conf", 1, "Service", 0, "Deadline", 0,
                "exact_deadline 10ms 10ms",
                &s->deadlines, s);
        assert_se(r >= 0);
        d = s->deadlines;
        assert_se(d);
        assert_se(d->min_duration == d->max_duration);

        /* Clean up */
        while (s->deadlines) {
                d = s->deadlines;
                LIST_REMOVE(deadlines, s->deadlines, d);
                free(d->name);
                free(d);
        }

        /* Very small durations */
        r = config_parse_deadline(
                "test.service", "test.conf", 2, "Service", 0, "Deadline", 0,
                "tiny_deadline 1us 2us",
                &s->deadlines, s);
        assert_se(r >= 0);
        d = s->deadlines;
        assert_se(d);
        assert_se(d->min_duration == 1);
        assert_se(d->max_duration == 2);

        /* Clean up */
        while (s->deadlines) {
                d = s->deadlines;
                LIST_REMOVE(deadlines, s->deadlines, d);
                free(d->name);
                free(d);
        }

        /* Very large durations */
        r = config_parse_deadline(
                "test.service", "test.conf", 3, "Service", 0, "Deadline", 0,
                "long_deadline 1min 10min",
                &s->deadlines, s);
        assert_se(r >= 0);
        d = s->deadlines;
        assert_se(d);
        assert_se(d->min_duration == 60 * USEC_PER_SEC);
        assert_se(d->max_duration == 600 * USEC_PER_SEC);
}

DEFINE_TEST_MAIN(LOG_DEBUG);
