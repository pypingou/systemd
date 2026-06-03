/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Simple deadline validation logic test that doesn't require systemd */

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>

typedef uint64_t usec_t;

#define USEC_PER_MSEC 1000ULL

/* Simulate deadline validation logic */
static bool validate_deadline(usec_t elapsed, usec_t min_duration, usec_t max_duration) {
        if (elapsed < min_duration)
                return false; /* Underrun */
        if (elapsed > max_duration)
                return false; /* Overrun */
        return true; /* Within bounds */
}

int main(void) {
        usec_t min = 10 * USEC_PER_MSEC; /* 10ms */
        usec_t max = 50 * USEC_PER_MSEC; /* 50ms */

        printf("Testing deadline validation logic...\n");
        printf("Deadline range: %lu - %lu μs (%lu - %lu ms)\n",
               (unsigned long)min, (unsigned long)max,
               (unsigned long)(min/1000), (unsigned long)(max/1000));

        /* Test 1: Within bounds (should pass) */
        usec_t elapsed = 30 * USEC_PER_MSEC;
        assert(validate_deadline(elapsed, min, max) == true);
        printf("✓ Test 1 passed: 30ms is within 10-50ms bounds\n");

        /* Test 2: Underrun (should fail) */
        elapsed = 5 * USEC_PER_MSEC;
        assert(validate_deadline(elapsed, min, max) == false);
        printf("✓ Test 2 passed: 5ms triggers underrun (< 10ms)\n");

        /* Test 3: Overrun (should fail) */
        elapsed = 60 * USEC_PER_MSEC;
        assert(validate_deadline(elapsed, min, max) == false);
        printf("✓ Test 3 passed: 60ms triggers overrun (> 50ms)\n");

        /* Test 4: Exactly at min (should pass) */
        elapsed = min;
        assert(validate_deadline(elapsed, min, max) == true);
        printf("✓ Test 4 passed: Exactly at minimum bound\n");

        /* Test 5: Exactly at max (should pass) */
        elapsed = max;
        assert(validate_deadline(elapsed, min, max) == true);
        printf("✓ Test 5 passed: Exactly at maximum bound\n");

        /* Test 6: Just below min (should fail) */
        elapsed = min - 1;
        assert(validate_deadline(elapsed, min, max) == false);
        printf("✓ Test 6 passed: Just below minimum triggers underrun\n");

        /* Test 7: Just above max (should fail) */
        elapsed = max + 1;
        assert(validate_deadline(elapsed, min, max) == false);
        printf("✓ Test 7 passed: Just above maximum triggers overrun\n");

        /* Test 8: Zero window (min == max) */
        min = max = 10 * USEC_PER_MSEC;
        elapsed = 10 * USEC_PER_MSEC;
        assert(validate_deadline(elapsed, min, max) == true);
        printf("✓ Test 8 passed: Exact match with zero window\n");

        printf("\n✅ All 8 tests passed!\n");
        printf("Deadline validation logic is correct.\n");

        return 0;
}
