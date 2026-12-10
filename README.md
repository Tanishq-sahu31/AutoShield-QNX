\# AutoShield

\### QNX-Based Automotive System Health Monitoring and Fault Recovery Prototype

\*\*Built for:\*\* QNX Global Hackathon 2026

\*\*Category:\*\* Automotive \& Mobility

\*\*Platform:\*\* QNX Neutrino 8.0

\*\*Architecture:\*\* x86_64

\---

\## 1. Overview

AutoShield is a QNX-based automotive system health monitoring and fault recovery prototype designed to demonstrate continuous system monitoring, fault detection, process supervision, and automatic recovery.

The project monitors system resources, simulates automotive telemetry, identifies abnormal operating conditions, and supervises its own monitoring process through inter-process communication (IPC).

When the monitoring process crashes or becomes unresponsive, the Supervisor detects the failure and attempts to restart it automatically.

AutoShield also maintains recovery logs and generates a unified system health report.

\## 2. Problem Statement

Modern automotive computing platforms depend on reliable software execution and continuous system monitoring.

Unexpected process failures, resource exhaustion, and abnormal operating conditions can affect system availability and reliability.

AutoShield explores a software-based approach to these challenges by combining:

\- Continuous system resource monitoring.

\- Automotive telemetry simulation.

\- Fault detection and classification.

\- Process-level fault supervision.

\- IPC heartbeat monitoring.

\- Automatic process restart.

\- Recovery event logging and analytics.

\## 3. Key Features

\### System Health Monitoring

\- CPU utilization monitoring.

\- Individual CPU utilization.

\- Memory usage monitoring.

\- Disk utilization monitoring.

\- Process and thread monitoring.

\- QNX system information.

\### Automotive Telemetry Simulation

\- Engine temperature.

\- Coolant temperature.

\- Battery voltage.

\- Oil pressure.

\- Vehicle speed.

\### Fault Detection

\- CPU threshold analysis.

\- Memory threshold analysis.

\- Disk utilization analysis.

\- Vehicle parameter threshold analysis.

\- Fault severity classification.

\- Fault event logging.

\### Automatic Process Recovery

\- Dedicated Supervisor process.

\- Parent-child process supervision.

\- POSIX pipe-based IPC.

\- Heartbeat monitoring.

\- Process termination detection.

\- Automatic monitor restart.

\- Maximum restart-attempt limit.

\### Recovery Analytics

\- Monitor launch statistics.

\- Process termination statistics.

\- Restart attempt statistics.

\- Heartbeat timeout statistics.

\- Restart limit events.

\- Supervisor shutdown statistics.

\### Unified Health Reporting

Combines the latest system health snapshot with historical recovery statistics.

\---

\## 4. System Architecture

```text

&#x20;                AUTOSHIELD

&#x20;                     |

&#x20;         +-----------+-----------+

&#x20;         |                       |

&#x20;   SYSTEM MONITOR           SUPERVISOR

&#x20;         |                       |

&#x20;   +-----+------+          PROCESS CONTROL

&#x20;   |     |      |                |

&#x20;  CPU  MEMORY  DISK          IPC PIPE

&#x20;   |     |      |                |

&#x20;   +-----+------+           HEARTBEATS

&#x20;         |                       |

&#x20;   VEHICLE TELEMETRY             |

&#x20;         |                       |

&#x20;    FAULT DETECTION          FAILURE DETECTION

&#x20;         |                       |

&#x20;    HEALTH SNAPSHOT          AUTO RESTART

&#x20;         |                       |

&#x20;         +-----------+-----------+

&#x20;                     |

&#x20;              RECOVERY LOG

&#x20;                     |

&#x20;             RECOVERY ANALYTICS

&#x20;                     |

&#x20;             UNIFIED HEALTH

&#x20;                  REPORT

```

## System Architecture

The following diagram illustrates AutoShield's monitoring,
process supervision, heartbeat communication, and recovery workflow.

![AutoShield Architecture](assets/autoshield-architecture.png)

\## 5. Technology Stack

| Technology | Purpose |

|---|---|

| C | Core application development |

| QNX Neutrino 8.0 | Target operating system |

| QNX SDP 8.0 | Development and compilation |

| QEMU | Virtualized testing environment |

| POSIX Processes | Process supervision |

| POSIX Pipes | IPC heartbeat communication |

| Signals | Process termination and shutdown |

| File I/O | Fault and recovery logging |

\## 6. Project Components

| Component | Responsibility |

|---|---|

| `autoshield.c` | Main monitoring application |

| `system\_monitor.c` | System and vehicle health monitoring |

| `system\_monitor.h` | Monitoring function interface |

| `autoshield\_supervisor.c` | Process supervision and recovery |

| `autoshield\_worker.c` | Earlier standalone recovery demonstration |

| `recovery\_manager.c` | Earlier standalone recovery demonstration |

| `recovery\_analytics.c` | Recovery log analysis |

| `autoshield\_report.c` | Unified health report |

The standalone worker and recovery manager were used to validate the recovery mechanism before integrating process supervision with the actual monitoring application.

\## 7. How Recovery Works

1\. The Supervisor creates an IPC pipe.

2\. The Supervisor launches the monitoring application as a child process.

3\. The monitoring application performs its system health scan.

4\. After a completed scan, it sends a heartbeat through the pipe.

5\. The Supervisor receives and monitors heartbeat messages.

6\. If the child terminates or heartbeat communication times out, the Supervisor detects the failure.

7\. The Supervisor terminates the unresponsive child when necessary.

8\. It launches a replacement monitoring process.

9\. Recovery events are recorded in the recovery log.

The current prototype allows up to three restart attempts per Supervisor session.

\## 8. Build Instructions

The following commands assume the QNX compiler is available in the Windows development environment.

Compile the monitoring application:

```bash

qcc -Vgcc\_ntox86\_64 -Wall -Wextra \\

\-o autoshield\_monitor autoshield.c system\_monitor.c

```

Compile the Supervisor:

```bash

qcc -Vgcc\_ntox86\_64 -Wall -Wextra \\

\-o autoshield\_supervisor autoshield\_supervisor.c

```

Compile recovery analytics:

```bash

qcc -Vgcc\_ntox86\_64 -Wall -Wextra \\

\-o recovery\_analytics recovery\_analytics.c

```

Compile unified reporting:

```bash

qcc -Vgcc\_ntox86\_64 -Wall -Wextra \\

\-o autoshield\_report autoshield\_report.c

```

\## 9. Deployment and Execution

Transfer the compiled binaries to the QNX target.

Example:

```bash

scp autoshield\_monitor qnxuser@QNX\_IP:/home/qnxuser/

scp autoshield\_supervisor qnxuser@QNX\_IP:/home/qnxuser/

scp recovery\_analytics qnxuser@QNX\_IP:/home/qnxuser/

scp autoshield\_report qnxuser@QNX\_IP:/home/qnxuser/

```

On QNX:

```bash

cd /home/qnxuser



chmod +x autoshield\_monitor

chmod +x autoshield\_supervisor

chmod +x recovery\_analytics

chmod +x autoshield\_report

```

Start AutoShield:

```bash

./autoshield\_supervisor

```

Generate recovery statistics:

```bash

./recovery\_analytics

```

Generate the unified health report:

```bash

./autoshield\_report

```

\## 10. Testing and Validation

AutoShield was executed on QNX Neutrino 8.0 using a QEMU-based environment.

The following tests were performed:

| Test | Result |

|---|---|

| System resource monitoring | Passed |

| Automotive telemetry simulation | Passed |

| Vehicle fault detection | Passed |

| IPC heartbeat communication | Passed |

| Normal process supervision | Passed |

| Monitor crash detection | Passed |

| Automatic monitor restart | Passed |

| Recovery event logging | Passed |

| Recovery analytics | Passed |

| Unified health reporting | Passed |

\### Demonstrated Recovery Test

The monitoring process was deliberately terminated during testing.

The Supervisor detected the process termination and launched a replacement process.

The recorded events included:

```text

MONITOR\_PROCESS\_TERMINATED

MONITOR\_RESTART\_INITIATED

MONITOR\_STARTED

```

The replacement process had a different PID while the Supervisor remained running.

The demonstrated restart completed approximately two seconds after the termination event.

\### Example Recovery Statistics

One recorded test report contained:

| Metric | Result |

|---|---:|

| Monitor launches | 7 |

| Process terminations | 3 |

| Restart attempts | 3 |

| Heartbeat timeouts | 0 |

| Restart limit events | 1 |

| Supervisor shutdowns | 3 |

These figures represent historical test records, not production reliability measurements.

\---

\## 11. Current Limitations

\- Automotive telemetry is simulated rather than collected from physical sensors.

\- The prototype supervises the AutoShield monitoring process, not vehicle ECUs or safety-critical automotive services.

\- Recovery analytics currently count historical events rather than performing full event correlation.

\- The health report uses the latest saved health snapshot.

\- The prototype has been tested in a QEMU-based QNX environment rather than on physical automotive hardware.

\## 12. Future Scope

Potential improvements include:

\- Integration with real automotive sensors.

\- CAN bus communication.

\- Automotive ECU health monitoring.

\- More advanced failure classification.

\- Recovery success-rate calculation.

\- Structured event correlation.

\- Live monitoring dashboard.

\- Secure telemetry communication.

\- Persistent recovery history.

\- More sophisticated recovery policies.

\## 13. Project Goal

AutoShield demonstrates how QNX process management, IPC, system monitoring, and recovery mechanisms can be combined into a prototype for automotive software reliability.

The project is intended as an educational and experimental foundation for further automotive reliability engineering.

\---

\*\*AutoShield — Monitor. Detect. Recover.\*\*
