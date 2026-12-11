# AutoShield — System Architecture

## 1. Purpose and scope

AutoShield is a C-based educational prototype that runs on QNX Neutrino 8.0 x86_64. It combines QNX resource monitoring, simulated vehicle telemetry, threshold-based fault classification, a supervising parent process, heartbeat IPC, process restart, persistent event logs, and command-line reporting utilities.

The prototype is demonstrated in QNX running under QEMU on a Windows 11 development laptop. The telemetry source is a separate simulator process. It sends UDP messages to the receiver on the same QNX target through the loopback interface. There is no physical sensor or CAN-bus integration.

## 2. Component map

### 2.1 Vehicle telemetry simulator

**Source:** `src/vehicle_simulator.c`

The simulator generates a sequence number and five values:

- Engine temperature (°C)
- Coolant temperature (°C)
- Battery voltage (V)
- Oil pressure (PSI)
- Vehicle speed (km/h)

It sends a comma-separated UDP datagram to `127.0.0.1:46000` every two seconds. Modes:

| Mode | Representative values | Expected classification |
|---|---|---|
| `normal` | 90°C engine, 88°C coolant, 12.6 V, 35 PSI, 60 km/h | HEALTHY |
| `warning` | 110°C engine, 108°C coolant, 12.4 V, 32 PSI, 75 km/h | WARNING |
| `battery` | 92°C engine, 90°C coolant, 11.5 V, 18 PSI, 45 km/h | WARNING |
| `critical` | 120°C engine, 115°C coolant, 10.9 V, 12 PSI, 80 km/h | CRITICAL |
| `cycle` | Rotates through all four scenarios | HEALTHY / WARNING / CRITICAL |

The values and thresholds are demonstration inputs, not engineering limits for a real vehicle.

### 2.2 Telemetry contract and receiver

**Sources:** `src/vehicle_telemetry.h`, `src/vehicle_telemetry_receiver.c`

The shared `VehicleTelemetry` structure represents the six fields in each UDP message: sequence plus the five measurements.

The receiver:

1. Creates a UDP socket and binds to loopback port `46000`.
2. Sets a five-second receive timeout.
3. Receives one datagram during each monitoring pass.
4. Parses the six expected fields and rejects malformed or trailing non-whitespace data.
5. Rejects non-finite measurements.
6. Checks that the sequence is non-zero and measurements are within configured input bounds.
7. Rejects duplicate or non-increasing sequence numbers while the receiver process is alive.

The last accepted sequence is held in process memory. It resets when the monitor process restarts; it is not a persistent anti-replay counter. The receiver currently consumes one datagram per monitoring pass and does not explicitly drain a backlog or enforce a timestamp-based freshness limit.

### 2.3 System monitoring and vehicle fault classification

**Sources:** `src/autoshield.c`, `src/system_monitor.c`, `src/system_monitor.h`

The monitoring engine collects selected QNX system data:

- System and CPU information
- Overall and per-CPU utilization
- Process/thread information
- Disk/filesystem utilization
- Memory usage

It then receives a telemetry datagram and evaluates engine temperature, coolant temperature, battery voltage, and oil pressure using the demonstration thresholds in the source. The highest active severity determines vehicle health:

- `0`: HEALTHY
- `1`: WARNING
- `2`: CRITICAL

The monitor also tracks fault-state transitions in memory and appends vehicle fault events to its fault log. Vehicle speed is displayed as a measurement; it is not currently used by the fault classifier.

The overall system health is calculated from CPU, memory, disk, and vehicle health. A saved health snapshot contains four numeric values in this order:

```text
CPU_STATUS MEMORY_STATUS DISK_STATUS VEHICLE_STATUS
```

### 2.4 Telemetry communication-state persistence

**Source:** `src/system_monitor.c`

The monitor stores whether telemetry was available during the last completed monitoring pass:

- `0`: telemetry unavailable
- `1`: telemetry available

When communication changes, it appends one of these events:

- `TELEMETRY_LOST`
- `TELEMETRY_RESTORED`

These files are stored under the QNX account home directory:

- `/home/qnxuser/autoshield_telemetry_state.txt`
- `/home/qnxuser/autoshield_telemetry_events.log`

A telemetry-restored event means that valid telemetry was received again after a previously recorded unavailable state. It does not mean that an underlying physical vehicle fault was repaired.

### 2.5 Process Supervisor

**Source:** `src/autoshield_supervisor.c`

The Supervisor is the parent process for `autoshield_monitor`. It:

- Creates a POSIX pipe for heartbeat communication.
- Uses `fork()` and `execl()` to launch the monitor child.
- Passes the pipe's write descriptor to the child as a command-line argument.
- Reads heartbeat bytes from the nonblocking pipe.
- Uses `waitpid(..., WNOHANG)` to detect child termination.
- Detects a heartbeat timeout.
- Logs monitor termination and restart events.
- Attempts up to three restarts per Supervisor session.

The current constants are:

| Setting | Value |
|---|---:|
| Maximum restart attempts | 3 per Supervisor session |
| Heartbeat timeout | 15 seconds |
| Initial startup grace period | 30 seconds |
| Delay before restart | 2 seconds |

The monitor sends a heartbeat **after** a monitoring pass completes. Therefore, heartbeat delivery depends on the monitoring pass returning; the heartbeat is not an independent watchdog thread.

### 2.6 Recovery analytics and unified report

**Sources:** `src/recovery_analytics.c`, `src/autoshield_report.c`

Recovery Analytics counts selected event records in the Supervisor recovery log. The Unified Health Report reads the most recently saved health snapshot and combines its four component states with historical recovery-event counts.

These utilities are command-line readers. The report is not a live dashboard, and event counts do not by themselves establish verified recovery success or production reliability.

## 3. Runtime data flow

```text
                 QNX Neutrino 8.0 target (QEMU)
  ┌───────────────────────────────────────────────────────────────┐
  │                                                               │
  │  vehicle_simulator                                            │
  │       │                                                       │
  │       │ UDP / 127.0.0.1:46000                                 │
  │       ▼                                                       │
  │  vehicle_telemetry_receiver                                   │
  │       │                                                       │
  │       ▼                                                       │
  │  system_monitor  ◄──────── QNX system information              │
  │       │                                                       │
  │       ├── vehicle fault classification                        │
  │       ├── health snapshot                                     │
  │       ├── telemetry state + transition log                    │
  │       └── vehicle fault log                                   │
  │                                                               │
  │  autoshield_supervisor                                        │
  │       │                                                       │
  │       ├── launches autoshield_monitor (child)                  │
  │       ├◄──── POSIX pipe heartbeat ─────────────────────────────┤
  │       ├── checks child exit / heartbeat timeout               │
  │       ├── restarts monitor within configured limit             │
  │       └── writes recovery log                                  │
  │                                                               │
  │  recovery_analytics ── reads recovery log                      │
  │  autoshield_report ─── reads health snapshot + recovery log    │
  │                                                               │
  └───────────────────────────────────────────────────────────────┘
```

The simulator and Supervisor are started in separate QNX shell sessions. The Supervisor launches the monitor. Analytics and reporting utilities can be run from another shell session after the corresponding files have been created.

## 4. Runtime files

Default paths assume the QNX user is `qnxuser`.

| File | Writer | Reader / purpose |
|---|---|---|
| `/home/qnxuser/autoshield_health.txt` | System monitor | Latest CPU, memory, disk, and vehicle state |
| `/home/qnxuser/autoshield_recovery.log` | Supervisor | Process starts, terminations, restart attempts, heartbeat timeouts, limit and shutdown events |
| `/home/qnxuser/autoshield_faults.log` | System monitor | Vehicle fault and fault-recovery transitions |
| `/home/qnxuser/autoshield_telemetry_state.txt` | System monitor | Persisted telemetry availability state (`0` / `1`) |
| `/home/qnxuser/autoshield_telemetry_events.log` | System monitor | Telemetry communication loss/restoration transitions |

The account name and absolute paths are currently compiled into the source. Changing the QNX username requires updating the paths consistently and rebuilding the affected programs.

## 5. Build relationships

Run the commands from the QNX-enabled Windows CMD terminal in the repository's `src` directory:

```cmd
qcc -Vgcc_ntox86_64 -Wall -Wextra -o autoshield_monitor autoshield.c system_monitor.c vehicle_telemetry_receiver.c -lsocket -lm
qcc -Vgcc_ntox86_64 -Wall -Wextra -o vehicle_simulator vehicle_simulator.c -lsocket
qcc -Vgcc_ntox86_64 -Wall -Wextra -o autoshield_supervisor autoshield_supervisor.c
qcc -Vgcc_ntox86_64 -Wall -Wextra -o recovery_analytics recovery_analytics.c
qcc -Vgcc_ntox86_64 -Wall -Wextra -o autoshield_report autoshield_report.c
```

The QNX x86_64 binaries are transferred to the QNX target with SSH/SCP. Do not commit compiled target binaries, QNX installers, VM images, license files, or credentials to the source repository.

## 6. Verified prototype tests

The following behaviors were demonstrated in the QNX 8.0 x86_64 QEMU environment:

- QNX CPU, memory, disk, process, and system information displayed.
- Normal telemetry classified as HEALTHY.
- Warning telemetry classified as WARNING with two active faults.
- Battery scenario classified as WARNING with two active faults.
- Critical telemetry classified as CRITICAL with four active faults.
- Stopping the simulator caused a five-second receive timeout, telemetry state `0`, and a `TELEMETRY_LOST` event.
- Restarting the simulator and running the monitor again saved state `1` and appended `TELEMETRY_RESTORED`.
- Supervisor heartbeat messages were observed.
- Killing the monitor child caused the Supervisor to launch a replacement process with a different PID; the recovery log recorded termination, restart initiation, and new monitor startup.

The maximum-restart-limit behavior is implemented in the Supervisor source, but the final repeated-failure scenario was not verified in the latest test session. Do not describe that scenario as tested until it has been run and its `MAX_RESTART_LIMIT_REACHED` log entry has been observed.

## 7. Limitations and safety boundaries

- Vehicle telemetry is simulated. There is no physical sensor, CAN driver, CAN-bus input, or ECU connection.
- The simulator sends UDP over localhost; the current design is a laptop/QEMU demonstration path.
- The Supervisor supervises the AutoShield monitor process only. It does not supervise actual vehicle ECUs or safety-critical vehicle services.
- Heartbeats are emitted after completed monitor passes; a blocked scan can delay the next heartbeat.
- Sequence-number tracking is process-local and resets when the receiver process restarts.
- The monitor receives one datagram per pass. It does not currently implement a full timestamped queue, multi-sensor arbitration, or persistent anti-replay tracking.
- Vehicle thresholds and generated values are demonstration parameters, not validated automotive limits.
- The health report reads a saved snapshot, not live telemetry.
- Recovery Analytics counts historical event records; it does not fully correlate every restart with verified recovery or calculate production reliability metrics.
- The prototype was exercised in QEMU, not validated on physical vehicle hardware.
- AutoShield is not certified, safety-rated, or suitable for controlling a real vehicle or making real-world safety decisions.

## 8. Future work

- Add a hardware-specific data acquisition adapter for a supported vehicle network interface.
- Design a resilient telemetry queue with timestamps, freshness checks, and explicit loss policies.
- Make configuration paths and thresholds external and target-specific.
- Decouple heartbeat generation from the monitoring scan.
- Correlate recovery attempts with explicit recovery verification.
- Add automated repeatable fault-injection tests and test reports.
- Validate on an authorized physical QNX target with appropriate engineering and safety processes.
