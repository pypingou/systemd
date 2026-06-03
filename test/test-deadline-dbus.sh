#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-or-later
#
# Test script for deadline monitoring D-Bus interface
#
# Usage: ./test-deadline-dbus.sh [service-name]
#

set -euo pipefail

SERVICE="${1:-deadline-test}"
UNIT_PATH="/org/freedesktop/systemd1/unit/$(systemd-escape --path "${SERVICE}.service")"

echo "=== Deadline Monitoring D-Bus Interface Test ==="
echo "Service: $SERVICE"
echo "Unit Path: $UNIT_PATH"
echo

# Check if service exists
if ! systemctl list-units --full --all | grep -q "$SERVICE.service"; then
    echo "ERROR: Service $SERVICE not found"
    echo "Please install deadline-test.service first (see DEADLINE_TESTING.md)"
    exit 1
fi

echo "1. Testing DeadlineMonitoring property..."
ENABLED=$(busctl get-property org.freedesktop.systemd1 "$UNIT_PATH" \
    org.freedesktop.systemd1.Service DeadlineMonitoring 2>/dev/null || echo "b false")
echo "   DeadlineMonitoring: $ENABLED"

if [[ "$ENABLED" != "b true" ]]; then
    echo "   WARNING: Deadline monitoring is not enabled for this service"
fi
echo

echo "2. Testing DeadlineEvaluationCycle property..."
CYCLE=$(busctl get-property org.freedesktop.systemd1 "$UNIT_PATH" \
    org.freedesktop.systemd1.Service DeadlineEvaluationCycle 2>/dev/null || echo "t 0")
CYCLE_VAL=$(echo "$CYCLE" | awk '{print $2}')
CYCLE_MS=$((CYCLE_VAL / 1000))
echo "   DeadlineEvaluationCycle: $CYCLE (${CYCLE_MS}ms)"
echo

echo "3. Testing Deadlines property..."
DEADLINES=$(busctl get-property org.freedesktop.systemd1 "$UNIT_PATH" \
    org.freedesktop.systemd1.Service Deadlines 2>/dev/null || echo "a(sttbbt) 0")
echo "   Raw output: $DEADLINES"
echo

# Parse and display deadlines in human-readable format
echo "4. Parsing deadline information..."
if echo "$DEADLINES" | grep -q "a(sttbbt) 0"; then
    echo "   No deadlines configured"
else
    # Extract deadline count
    COUNT=$(echo "$DEADLINES" | grep -o "a(sttbbt) [0-9]*" | awk '{print $2}')
    echo "   Number of deadlines: $COUNT"
    echo

    # Note: Parsing complex D-Bus output in shell is tricky
    # For production use, consider using Python/gdbus instead
    echo "   For detailed parsing, use the Python script or gdbus tool"
fi
echo

echo "5. Testing with systemctl show..."
systemctl show "$SERVICE" --property=DeadlineMonitoring,DeadlineEvaluationCycle
echo

echo "6. Introspecting the D-Bus interface..."
echo "   Looking for Deadline* properties in interface..."
busctl introspect org.freedesktop.systemd1 "$UNIT_PATH" \
    org.freedesktop.systemd1.Service 2>/dev/null | grep -i deadline || true
echo

echo "=== Test Complete ==="
echo
echo "To monitor deadline changes in real-time, run:"
echo "  busctl monitor org.freedesktop.systemd1 --match \"path='$UNIT_PATH'\""
echo
echo "To get detailed deadline information, use the Python script:"
echo "  python3 test-deadline-dbus.py $SERVICE"
