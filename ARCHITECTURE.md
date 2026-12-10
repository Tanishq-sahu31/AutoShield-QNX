\# AutoShield — System Architecture



\## 1. Architecture Overview



AutoShield consists of a system monitoring application, a process supervisor, an IPC heartbeat mechanism, and a recovery analytics component.



The application is executed on QNX Neutrino 8.0.



\## 2. Main Components



\### A. System Monitoring Engine



Source files:

\- autoshield.c

\- system\_monitor.c

\- system\_monitor.h



Responsibilities:

\- CPU utilization monitoring.

\- Memory utilization monitoring.

\- Disk utilization monitoring.

\- Process and thread monitoring.

\- Automotive telemetry simulation.

\- Fault detection and classification.

\- Health snapshot generation.



\### B. Process Supervisor



Source file:

\- autoshield\_supervisor.c



Responsibilities:

\- Launch monitoring application.

\- Maintain child process supervision.

\- Receive IPC heartbeats.

\- Detect unexpected process termination.

\- Detect heartbeat timeout.

\- Restart monitoring process.

\- Enforce restart-attempt limit.



\### C. IPC Communication



Technology: POSIX pipe.



The monitoring application sends a heartbeat after completing a monitoring scan.



The Supervisor reads heartbeat messages through the pipe.



A missing heartbeat beyond the configured timeout triggers recovery.



\### D. Recovery Logging



File:

\- /home/qnxuser/autoshield\_recovery.log



Records:

\- Monitor startup.

\- Process termination.

\- Restart initiation.

\- Heartbeat timeout.

\- Restart limit reached.

\- Supervisor shutdown.



\### E. Recovery Analytics



Source file:

\- recovery\_analytics.c



Reads historical recovery events and calculates event counts.



\### F. Unified Health Reporting



Source file:

\- autoshield\_report.c



Combines:

\- Latest saved CPU health.

\- Latest saved memory health.

\- Latest saved disk health.

\- Latest saved vehicle health.

\- Historical recovery statistics.



\## 3. Data Flow



1\. The Supervisor launches the monitoring application.

2\. The monitoring application collects system information.

3\. Vehicle telemetry is simulated and analyzed.

4\. The monitoring application saves a health snapshot.

5\. A heartbeat is sent to the Supervisor after each completed scan.

6\. The Supervisor checks process state and heartbeat availability.

7\. If the monitoring process terminates, the Supervisor initiates recovery.

8\. A replacement monitoring process is launched.

9\. Recovery events are stored in the log.

10\. Analytics and reporting applications read the stored information.



\## 4. Recovery Mechanism



The recovery mechanism uses:



\- fork()

\- exec()

\- waitpid()

\- pipe()

\- read()

\- write()

\- kill()

\- POSIX signals



The Supervisor allows a maximum of three restart attempts per session.



The configured heartbeat timeout is 15 seconds, with a 30-second initial startup grace period.



\## 5. Execution Environment



| Property | Configuration |

|---|---|

| Operating System | QNX Neutrino |

| Version | 8.0 |

| Architecture | x86\_64 |

| Development Environment | Windows 11 |

| Virtualization | QEMU |

| Compiler | QNX qcc |

| Language | C |



\## 6. Architecture Limitations



\- Vehicle telemetry is simulated.

\- The Supervisor protects the AutoShield monitoring process, not actual vehicle ECUs.

\- The health report uses a saved snapshot rather than a live data stream.

\- Recovery analytics currently count event records without correlating every restart attempt to a verified recovery.



\## 7. Future Enhancements



\- Real automotive sensor integration.

\- CAN bus communication.

\- ECU monitoring.

\- Structured fault correlation.

\- Recovery success-rate analytics.

\- Live health dashboard.

\- Enhanced recovery policies.

