# Deadline Monitoring API Examples

This document demonstrates how to use the systemd deadline monitoring API.

## Two Approaches

### Approach 1: Manual sd_notify() (Backward Compatible)

```c
#include <systemd/sd-daemon.h>

/* Start a deadline */
sd_notify(0, "DEADLINE_START=my_operation");

/* Do work */
process_data();

/* Stop the deadline */
sd_notify(0, "DEADLINE_STOP=my_operation");
```

### Approach 2: Helper Functions (Recommended)

```c
#include <systemd/sd-daemon.h>

/* Start a deadline (timing from unit file) */
sd_notify_deadline_start("my_operation");

/* Do work */
process_data();

/* Stop the deadline */
sd_notify_deadline_stop("my_operation");
```

### Approach 3: Inline Timing Constraints

```c
#include <systemd/sd-daemon.h>

/* Start with explicit min/max in microseconds */
sd_notify_deadline_start_usec("my_operation",
                               10000,   /* min: 10ms */
                               50000);  /* max: 50ms */

/* Do work */
process_data();

/* Stop the deadline */
sd_notify_deadline_stop("my_operation");
```

## Complete Example

```c
#include <systemd/sd-daemon.h>
#include <unistd.h>
#include <stdio.h>

int main(void) {
    /* Notify ready */
    sd_notify(0, "READY=1");

    while (1) {
        /* Start deadline monitoring */
        if (sd_notify_deadline_start("frame_processing") < 0) {
            fprintf(stderr, "Failed to start deadline\n");
        }

        /* Do your work here */
        process_frame();

        /* Stop deadline monitoring */
        if (sd_notify_deadline_stop("frame_processing") < 0) {
            fprintf(stderr, "Failed to stop deadline\n");
        }

        /* Watchdog ping (optional, can coexist with deadlines) */
        sd_notify(0, "WATCHDOG=1");

        /* Sleep between iterations */
        usleep(100000); /* 100ms */
    }

    return 0;
}
```

## RAII-Style Usage with Cleanup Attribute

For C11 or later with GCC/Clang extensions:

```c
#include <systemd/sd-daemon.h>

static inline void deadline_cleanup(const char **name) {
    if (*name)
        sd_notify_deadline_stop(*name);
}

#define DEADLINE_GUARD(name) \
    __attribute__((cleanup(deadline_cleanup))) const char *_deadline = (name); \
    sd_notify_deadline_start(name)

int process_data(void) {
    DEADLINE_GUARD("data_processing");
    
    /* Work happens here */
    /* Deadline automatically stopped when function returns */
    
    return 0;
}
```

## Error Handling

All helper functions return:
- `> 0` on success (notification sent)
- `0` if notifications are not supported (not running under systemd)
- `< 0` on error (negative errno value)

```c
int r;

r = sd_notify_deadline_start("critical_op");
if (r < 0) {
    fprintf(stderr, "Failed to notify systemd: %s\n", strerror(-r));
    /* Handle error or continue without monitoring */
}

/* Do work */

r = sd_notify_deadline_stop("critical_op");
if (r < 0) {
    fprintf(stderr, "Failed to stop deadline: %s\n", strerror(-r));
}
```

## Unit File Configuration

### Example 1: Static Deadlines (Recommended)

```ini
[Service]
Type=notify
ExecStart=/usr/bin/myapp

DeadlineMonitoring=yes
Deadline=frame_processing 10ms 50ms
Deadline=data_sync 5ms 20ms
DeadlineEvaluationCycle=20ms
```

Application code:
```c
sd_notify_deadline_start("frame_processing");
/* ... */
sd_notify_deadline_stop("frame_processing");
```

### Example 2: Dynamic Deadlines

```ini
[Service]
Type=notify
ExecStart=/usr/bin/myapp

DeadlineMonitoring=yes
DeadlineEvaluationCycle=20ms
```

Application code:
```c
/* Define timing constraints in code */
sd_notify_deadline_start_usec("frame_processing", 10000, 50000);
/* ... */
sd_notify_deadline_stop("frame_processing");
```

### Example 3: Mixed Approach

```ini
[Service]
Type=notify
ExecStart=/usr/bin/myapp

DeadlineMonitoring=yes
Deadline=critical_path 1ms 5ms  # Static, safety-critical
DeadlineEvaluationCycle=10ms
```

Application code:
```c
/* Use static deadline */
sd_notify_deadline_start("critical_path");
/* ... */
sd_notify_deadline_stop("critical_path");

/* Use dynamic deadline for non-critical path */
sd_notify_deadline_start_usec("background_task", 100000, 500000);
/* ... */
sd_notify_deadline_stop("background_task");
```

## Best Practices

### 1. Name Your Deadlines Descriptively

```c
/* Good */
sd_notify_deadline_start("sensor_fusion_update");
sd_notify_deadline_start("lidar_point_cloud_processing");

/* Bad */
sd_notify_deadline_start("operation1");
sd_notify_deadline_start("x");
```

### 2. Always Pair START and STOP

```c
/* Good */
sd_notify_deadline_start("op");
if (error_condition)
    goto cleanup;
do_work();
cleanup:
sd_notify_deadline_stop("op");

/* Bad - missing stop on error path */
sd_notify_deadline_start("op");
if (error_condition)
    return -1;  /* STOP never called! */
do_work();
sd_notify_deadline_stop("op");
```

### 3. Use Realistic Min/Max Values

```c
/* Good - realistic bounds based on profiling */
sd_notify_deadline_start_usec("rendering", 16000, 20000); /* 16-20ms for 60fps */

/* Bad - too tight, will cause false violations */
sd_notify_deadline_start_usec("rendering", 16666, 16667); /* 1μs window is unrealistic */

/* Bad - too loose, won't detect real problems */
sd_notify_deadline_start_usec("rendering", 1000, 1000000); /* 1ms-1s is too wide */
```

### 4. Don't Nest Same Deadline

```c
/* Bad - nested same deadline name */
sd_notify_deadline_start("op");
sd_notify_deadline_start("op");  /* ERROR: already running */
sd_notify_deadline_stop("op");
sd_notify_deadline_stop("op");   /* ERROR: not running */

/* Good - use distinct names */
sd_notify_deadline_start("outer_op");
sd_notify_deadline_start("inner_op");
sd_notify_deadline_stop("inner_op");
sd_notify_deadline_stop("outer_op");
```

### 5. Balance Evaluation Cycle

```ini
# Too frequent - wastes CPU
DeadlineEvaluationCycle=1ms

# Good for most applications
DeadlineEvaluationCycle=20ms

# Too infrequent - delayed detection
DeadlineEvaluationCycle=1s
```

## Migration from Watchdog

If you currently use watchdog:

```c
/* Old watchdog approach */
while (1) {
    do_work();
    sd_notify(0, "WATCHDOG=1");
}
```

Migrate to deadlines:

```c
/* New deadline approach (watchdog still works too!) */
while (1) {
    sd_notify_deadline_start("work_cycle");
    do_work();
    sd_notify_deadline_stop("work_cycle");
    
    sd_notify(0, "WATCHDOG=1");  /* Can keep both */
}
```

Both can coexist in the same service!

## Comparison with SCORE Lifecycle

| Feature | SCORE Lifecycle | systemd Deadline |
|---------|-----------------|------------------|
| **API Style** | RAII (C++/Rust) | Explicit calls (C) |
| **IPC** | Shared memory | Unix socket |
| **Overhead** | ~100ns | ~1-10μs |
| **Integration** | Separate daemon | Built into systemd |
| **Config** | JSON files | Unit files |
| **Language** | C++/Rust | C |

Choose systemd deadline monitoring for:
- C applications
- Existing systemd services
- Unified service management

Choose SCORE Lifecycle for:
- C++/Rust applications
- Multi-OS (Linux + QNX)
- Lowest possible overhead
