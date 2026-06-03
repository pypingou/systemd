# D-Bus Interface for Deadline Monitoring

This document describes the D-Bus interface additions for deadline monitoring.

## Properties

### DeadlineMonitoring (boolean, read-only)

Whether deadline monitoring is enabled for this service.

```bash
busctl get-property org.freedesktop.systemd1 \
    /org/freedesktop/systemd1/unit/deadline_2dtest_2eservice \
    org.freedesktop.systemd1.Service \
    DeadlineMonitoring
```

Example output:
```
b true
```

### DeadlineEvaluationCycle (uint64, read-only)

The evaluation cycle interval in microseconds.

```bash
busctl get-property org.freedesktop.systemd1 \
    /org/freedesktop/systemd1/unit/deadline_2dtest_2eservice \
    org.freedesktop.systemd1.Service \
    DeadlineEvaluationCycle
```

Example output:
```
t 20000
```

### Deadlines (array of structs, read-only)

Array of deadline configurations and their current state.

**Signature:** `a(sttbbt)`

Each struct contains:
1. `s` - Deadline name (string)
2. `t` - Minimum duration in microseconds (uint64)
3. `t` - Maximum duration in microseconds (uint64)
4. `b` - Is currently running (boolean)
5. `b` - Underrun detected (boolean)
6. `t` - Elapsed time in microseconds if running, 0 if not (uint64)

```bash
busctl get-property org.freedesktop.systemd1 \
    /org/freedesktop/systemd1/unit/deadline_2dtest_2eservice \
    org.freedesktop.systemd1.Service \
    Deadlines
```

Example output:
```
a(sttbbt) 3 "process_frame" 10000 50000 true false 25134 "data_pipeline" 5000 20000 false false 0 "sensor_read" 2000 15000 false false 0
```

This shows three deadlines:
- **process_frame**: Currently running, 25.134ms elapsed (within 10-50ms range)
- **data_pipeline**: Not running (between invocations)
- **sensor_read**: Not running (between invocations)

## Using busctl to Monitor Deadlines

### Check if deadline monitoring is enabled

```bash
systemctl show deadline-test --property=DeadlineMonitoring
```

Output:
```
DeadlineMonitoring=yes
```

### View all deadline-related properties

```bash
systemctl show deadline-test | grep Deadline
```

Example output:
```
DeadlineMonitoring=yes
DeadlineEvaluationCycle=20ms
```

### Watch deadline state in real-time

```bash
busctl monitor org.freedesktop.systemd1 \
    /org/freedesktop/systemd1/unit/deadline_2dtest_2eservice
```

This will show property change signals as deadlines start and stop.

### Call introspection to see the interface

```bash
busctl introspect org.freedesktop.systemd1 \
    /org/freedesktop/systemd1/unit/deadline_2dtest_2eservice \
    org.freedesktop.systemd1.Service
```

Look for the Deadline* properties in the output.

## Using Python to Query Deadlines

```python
#!/usr/bin/env python3
import dbus

bus = dbus.SystemBus()
systemd = bus.get_object('org.freedesktop.systemd1',
                         '/org/freedesktop/systemd1/unit/deadline_2dtest_2eservice')
iface = dbus.Interface(systemd, dbus_interface='org.freedesktop.DBus.Properties')

# Get deadline monitoring status
enabled = iface.Get('org.freedesktop.systemd1.Service', 'DeadlineMonitoring')
print(f"Deadline Monitoring: {enabled}")

# Get evaluation cycle
cycle = iface.Get('org.freedesktop.systemd1.Service', 'DeadlineEvaluationCycle')
print(f"Evaluation Cycle: {cycle}μs ({cycle/1000}ms)")

# Get all deadlines
deadlines = iface.Get('org.freedesktop.systemd1.Service', 'Deadlines')
print(f"\nConfigured Deadlines ({len(deadlines)}):")
for name, min_us, max_us, is_running, underrun, elapsed in deadlines:
    status = "RUNNING" if is_running else "idle"
    if underrun:
        status += " (UNDERRUN)"
    print(f"  {name}:")
    print(f"    Range: {min_us/1000:.1f}ms - {max_us/1000:.1f}ms")
    print(f"    Status: {status}")
    if is_running:
        print(f"    Elapsed: {elapsed/1000:.1f}ms")
```

Example output:
```
Deadline Monitoring: True
Evaluation Cycle: 20000μs (20.0ms)

Configured Deadlines (3):
  process_frame:
    Range: 10.0ms - 50.0ms
    Status: RUNNING
    Elapsed: 25.1ms
  data_pipeline:
    Range: 5.0ms - 20.0ms
    Status: idle
  sensor_read:
    Range: 2.0ms - 15.0ms
    Status: idle
```

## Using gdbus to Query Deadlines

```bash
gdbus call --system \
    --dest org.freedesktop.systemd1 \
    --object-path /org/freedesktop/systemd1/unit/deadline_2dtest_2eservice \
    --method org.freedesktop.DBus.Properties.Get \
    org.freedesktop.systemd1.Service \
    Deadlines
```

## Monitoring for Violations

Watch the journal for deadline violations:

```bash
journalctl -u deadline-test -f | grep -i deadline
```

Or use D-Bus to watch the Result property:

```bash
busctl monitor org.freedesktop.systemd1 \
    --match "type='signal',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged',path='/org/freedesktop/systemd1/unit/deadline_2dtest_2eservice'"
```

When a deadline violation occurs, you'll see:
1. The `Deadlines` property changes (deadline stopped with underrun flag)
2. The `Result` property changes to "deadline"
3. The service state transitions to "failed"

## Integration with systemctl

Future enhancement could add:

```bash
systemctl deadline-status deadline-test
```

Which would show:
```
● deadline-test.service - Deadline Monitoring Test Service
     Deadline Monitoring: enabled
     Evaluation Cycle: 20ms
     Active Deadlines: 1/3

     ● process_frame (RUNNING, 25.1ms / 10.0-50.0ms)
       data_pipeline (idle, 5.0-20.0ms)
       sensor_read (idle, 2.0-15.0ms)
```

This would be implemented as a new command in `systemctl` that queries the D-Bus properties.

## D-Bus Signature Reference

| Property | Type | Signature | Description |
|----------|------|-----------|-------------|
| DeadlineMonitoring | boolean | `b` | Whether deadline monitoring is enabled |
| DeadlineEvaluationCycle | uint64 | `t` | Evaluation interval in microseconds |
| Deadlines | array | `a(sttbbt)` | Array of deadline states |

### Deadline Struct Fields

| Index | Type | Description |
|-------|------|-------------|
| 0 | string (`s`) | Deadline name |
| 1 | uint64 (`t`) | Minimum duration (μs) |
| 2 | uint64 (`t`) | Maximum duration (μs) |
| 3 | boolean (`b`) | Is running |
| 4 | boolean (`b`) | Underrun detected |
| 5 | uint64 (`t`) | Elapsed time (μs) |

## Security Considerations

The deadline monitoring properties are read-only and do not require special privileges to query. However, they may reveal information about service behavior and timing, which could be security-sensitive in some deployments.

To restrict access, use D-Bus policy:

```xml
<!-- /etc/dbus-1/system.d/deadline-monitoring.conf -->
<policy user="deadline-reader">
  <allow send_destination="org.freedesktop.systemd1"
         send_interface="org.freedesktop.DBus.Properties"
         send_member="Get"/>
  <allow send_destination="org.freedesktop.systemd1"
         send_interface="org.freedesktop.DBus.Properties"
         send_member="GetAll"/>
</policy>
```

## Example: Monitoring Dashboard

A simple monitoring script:

```bash
#!/bin/bash
# deadline-dashboard.sh

SERVICE="deadline-test"
UNIT_PATH="/org/freedesktop/systemd1/unit/$(systemd-escape --path "${SERVICE}.service")"

while true; do
    clear
    echo "=== Deadline Monitoring Dashboard ==="
    echo "Service: $SERVICE"
    echo "Time: $(date)"
    echo
    
    # Get properties
    ENABLED=$(busctl get-property org.freedesktop.systemd1 "$UNIT_PATH" \
        org.freedesktop.systemd1.Service DeadlineMonitoring 2>/dev/null | awk '{print $2}')
    
    if [ "$ENABLED" == "true" ]; then
        echo "Status: ENABLED"
        
        CYCLE=$(busctl get-property org.freedesktop.systemd1 "$UNIT_PATH" \
            org.freedesktop.systemd1.Service DeadlineEvaluationCycle 2>/dev/null | awk '{print $2}')
        echo "Evaluation Cycle: $((CYCLE/1000))ms"
        echo
        
        echo "Active Deadlines:"
        busctl call org.freedesktop.systemd1 "$UNIT_PATH" \
            org.freedesktop.DBus.Properties Get ss \
            org.freedesktop.systemd1.Service Deadlines 2>/dev/null | \
            grep -o '"[^"]*" [0-9]* [0-9]* [a-z]* [a-z]* [0-9]*' | \
            while read -r line; do
                echo "  $line"
            done
    else
        echo "Status: DISABLED"
    fi
    
    sleep 1
done
```

Run with:
```bash
chmod +x deadline-dashboard.sh
./deadline-dashboard.sh
```
