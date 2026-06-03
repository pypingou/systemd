# Deadline Monitoring Testing Guide

This directory contains test files for the systemd deadline monitoring feature.

## Files

- `deadline-test.service` - Example systemd service unit file
- `deadline-test.c` - Test application demonstrating deadline monitoring
- `DEADLINE_TESTING.md` - This file

## Building the Test Application

```bash
gcc -o deadline-test deadline-test.c -lsystemd
sudo cp deadline-test /usr/local/bin/
```

## Installing the Test Service

```bash
sudo cp deadline-test.service /etc/systemd/system/
sudo systemctl daemon-reload
```

## Running Tests

### Test 1: Normal Operation (Within Deadlines)

```bash
sudo systemctl start deadline-test
sudo systemctl status deadline-test
sudo journalctl -u deadline-test -f
```

Expected: Service runs normally, no violations.

### Test 2: Overrun Detection (Exceeds Max)

Edit the service to run with overrun mode:

```bash
sudo systemctl edit deadline-test
```

Add:
```ini
[Service]
ExecStart=
ExecStart=/usr/local/bin/deadline-test --mode=overrun
```

```bash
sudo systemctl restart deadline-test
sudo journalctl -u deadline-test -f
```

Expected output in journal:
```
Deadline 'process_frame' exceeded (limit 50ms, actual 60ms)!
Service entered SERVICE_STOP_DEADLINE state
Result: SERVICE_FAILURE_DEADLINE
```

### Test 3: Underrun Detection (Below Min)

```bash
sudo systemctl edit deadline-test
```

Add:
```ini
[Service]
ExecStart=
ExecStart=/usr/local/bin/deadline-test --mode=underrun
```

```bash
sudo systemctl restart deadline-test
sudo journalctl -u deadline-test -f
```

Expected output in journal:
```
Deadline 'process_frame' finished too early (min 10ms, actual 5ms)!
Service entered SERVICE_STOP_DEADLINE state
Result: SERVICE_FAILURE_DEADLINE
```

### Test 4: Multiple Deadlines

The test application cycles through three different deadlines:
- `process_frame`: 10ms - 50ms (every iteration)
- `data_pipeline`: 5ms - 20ms (every 2nd iteration)
- `sensor_read`: 2ms - 15ms (every 3rd iteration)

Watch the logs to see all three being monitored:

```bash
sudo journalctl -u deadline-test -f
```

### Test 5: Custom Duration

Test specific timing:

```bash
/usr/local/bin/deadline-test --duration=25
```

This will use 25ms for all operations.

## Verification Checklist

- [ ] Service starts successfully with DeadlineMonitoring=yes
- [ ] DEADLINE_START notifications are processed
- [ ] DEADLINE_STOP notifications are processed
- [ ] Overrun violations are detected and logged
- [ ] Underrun violations are detected and logged
- [ ] SERVICE_STOP_DEADLINE state is entered on violation
- [ ] SERVICE_FAILURE_DEADLINE result is set
- [ ] Evaluation cycle runs at configured interval (20ms)
- [ ] Multiple deadlines can be monitored simultaneously
- [ ] Traditional watchdog (WATCHDOG=1) still works
- [ ] Restart policies work with deadline failures

## Manual Testing

You can also test manually with `systemd-notify`:

```bash
# From a Type=notify service
systemd-notify DEADLINE_START=mydeadline
sleep 0.03  # 30ms work
systemd-notify DEADLINE_STOP=mydeadline
```

## Debugging

Enable debug logging:

```bash
sudo systemctl service-log-level systemd debug
sudo journalctl -u deadline-test -f
```

Check service state:

```bash
systemctl show deadline-test --property=ActiveState,SubState,Result
```

## Expected Behavior

### Normal Operation
```
1. DEADLINE_START received
2. Deadline timer started
3. Evaluation loop checks every 20ms (DeadlineEvaluationCycle)
4. DEADLINE_STOP received
5. Duration checked: min <= actual <= max
6. Success: deadline reset
```

### Overrun
```
1. DEADLINE_START received
2. Evaluation loop detects: elapsed > max_duration
3. Log error with actual vs expected time
4. service_enter_signal(SERVICE_STOP_DEADLINE, SERVICE_FAILURE_DEADLINE)
5. Service stops
6. Restart policy triggers (if configured)
```

### Underrun
```
1. DEADLINE_START received
2. DEADLINE_STOP received early
3. Check: elapsed < min_duration
4. Log error with actual vs expected time
5. service_enter_signal(SERVICE_STOP_DEADLINE, SERVICE_FAILURE_DEADLINE)
6. Service stops
7. Restart policy triggers (if configured)
```

## Troubleshooting

### Service fails to start

Check unit file syntax:
```bash
systemd-analyze verify deadline-test.service
```

### Deadlines not being monitored

Check if DeadlineMonitoring is enabled:
```bash
systemctl show deadline-test --property=DeadlineMonitoring
```

### Unknown deadline warnings

Ensure deadline names in sd_notify() match those in unit file:
```bash
grep "Deadline=" /etc/systemd/system/deadline-test.service
```

### Evaluation cycle not running

Check timer installation in systemd logs:
```bash
journalctl -u systemd --since "5 min ago" | grep deadline
```

## Performance Testing

Monitor evaluation cycle overhead:

```bash
perf record -e cpu-clock -a -g -- sleep 10
perf report
# Look for service_dispatch_deadline_eval
```

Expected: Minimal CPU usage (< 0.1% for 50ms cycle with few deadlines)

## Cleanup

```bash
sudo systemctl stop deadline-test
sudo systemctl disable deadline-test
sudo rm /etc/systemd/system/deadline-test.service
sudo rm /usr/local/bin/deadline-test
sudo systemctl daemon-reload
```
