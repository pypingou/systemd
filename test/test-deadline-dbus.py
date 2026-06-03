#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""
Test script for deadline monitoring D-Bus interface

Usage: ./test-deadline-dbus.py [service-name]
"""

import sys
import dbus
import subprocess


def get_unit_path(service_name):
    """Convert service name to D-Bus object path"""
    # Use systemd-escape to get the proper escaped name
    result = subprocess.run(
        ['systemd-escape', '--path', f'{service_name}.service'],
        capture_output=True,
        text=True,
        check=True
    )
    escaped = result.stdout.strip()
    return f'/org/freedesktop/systemd1/unit/{escaped}'


def format_time(microseconds):
    """Format microseconds as human-readable time"""
    if microseconds < 1000:
        return f"{microseconds}μs"
    elif microseconds < 1000000:
        return f"{microseconds/1000:.1f}ms"
    else:
        return f"{microseconds/1000000:.2f}s"


def test_deadline_dbus(service_name):
    """Test deadline monitoring D-Bus interface"""
    print("=== Deadline Monitoring D-Bus Interface Test (Python) ===")
    print(f"Service: {service_name}")
    print()

    try:
        bus = dbus.SystemBus()
        unit_path = get_unit_path(service_name)
        print(f"Unit Path: {unit_path}")
        print()

        systemd = bus.get_object('org.freedesktop.systemd1', unit_path)
        iface = dbus.Interface(systemd, dbus_interface='org.freedesktop.DBus.Properties')

        # Test 1: DeadlineMonitoring
        print("1. Testing DeadlineMonitoring property...")
        try:
            enabled = iface.Get('org.freedesktop.systemd1.Service', 'DeadlineMonitoring')
            print(f"   DeadlineMonitoring: {enabled}")
            if not enabled:
                print("   WARNING: Deadline monitoring is not enabled")
        except dbus.exceptions.DBusException as e:
            print(f"   ERROR: {e}")
        print()

        # Test 2: DeadlineEvaluationCycle
        print("2. Testing DeadlineEvaluationCycle property...")
        try:
            cycle = iface.Get('org.freedesktop.systemd1.Service', 'DeadlineEvaluationCycle')
            print(f"   DeadlineEvaluationCycle: {cycle}μs ({format_time(cycle)})")
        except dbus.exceptions.DBusException as e:
            print(f"   ERROR: {e}")
        print()

        # Test 3: Deadlines
        print("3. Testing Deadlines property...")
        try:
            deadlines = iface.Get('org.freedesktop.systemd1.Service', 'Deadlines')
            print(f"   Number of deadlines: {len(deadlines)}")
            print()

            if len(deadlines) == 0:
                print("   No deadlines configured")
            else:
                print("   Configured Deadlines:")
                for name, min_us, max_us, is_running, underrun, elapsed in deadlines:
                    print(f"\n   • {name}")
                    print(f"     Min Duration: {format_time(min_us)}")
                    print(f"     Max Duration: {format_time(max_us)}")
                    print(f"     Range: {format_time(min_us)} - {format_time(max_us)}")

                    status_parts = []
                    if is_running:
                        status_parts.append("RUNNING")
                        pct = (elapsed / max_us) * 100 if max_us > 0 else 0
                        print(f"     Elapsed: {format_time(elapsed)} ({pct:.1f}% of max)")
                    else:
                        status_parts.append("idle")

                    if underrun:
                        status_parts.append("UNDERRUN DETECTED")

                    status = ", ".join(status_parts)
                    print(f"     Status: {status}")

        except dbus.exceptions.DBusException as e:
            print(f"   ERROR: {e}")
        print()

        # Test 4: Get all service properties at once
        print("4. Getting all Service properties...")
        try:
            all_props = iface.GetAll('org.freedesktop.systemd1.Service')
            deadline_props = {k: v for k, v in all_props.items() if 'Deadline' in k}
            print(f"   Found {len(deadline_props)} deadline-related properties")
            for key in sorted(deadline_props.keys()):
                if key != 'Deadlines':  # Skip complex structure
                    print(f"   {key}: {deadline_props[key]}")
        except dbus.exceptions.DBusException as e:
            print(f"   ERROR: {e}")
        print()

        # Test 5: Service state
        print("5. Checking service state...")
        try:
            active_state = iface.Get('org.freedesktop.systemd1.Unit', 'ActiveState')
            sub_state = iface.Get('org.freedesktop.systemd1.Unit', 'SubState')
            result = iface.Get('org.freedesktop.systemd1.Service', 'Result')
            print(f"   ActiveState: {active_state}")
            print(f"   SubState: {sub_state}")
            print(f"   Result: {result}")

            if result == 'deadline':
                print("   ⚠ SERVICE FAILED DUE TO DEADLINE VIOLATION")
        except dbus.exceptions.DBusException as e:
            print(f"   ERROR: {e}")
        print()

        print("=== Test Complete ===")
        print()
        print("To monitor deadline changes in real-time, run:")
        print(f"  busctl monitor org.freedesktop.systemd1 --match \"path='{unit_path}'\"")
        print()
        print("To watch for violations:")
        print(f"  journalctl -u {service_name} -f | grep -i deadline")

    except dbus.exceptions.DBusException as e:
        print(f"ERROR: Failed to connect to D-Bus or access service")
        print(f"Details: {e}")
        print()
        print("Make sure:")
        print(f"  1. The service '{service_name}' exists and is loaded")
        print(f"  2. You have permission to access systemd D-Bus interface")
        print(f"  3. systemd version supports the Deadline properties")
        sys.exit(1)
    except subprocess.CalledProcessError:
        print("ERROR: systemd-escape command failed")
        print("Make sure systemd tools are installed")
        sys.exit(1)


def main():
    service_name = sys.argv[1] if len(sys.argv) > 1 else 'deadline-test'
    test_deadline_dbus(service_name)


if __name__ == '__main__':
    main()
