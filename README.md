# AutoShield
## QNX-Based Automotive System Health Monitoring and Fault Recovery Prototype

**Platform:** QNX Neutrino 8.0  
**Target architecture:** x86_64  
**Language:** C  
**Development host used for this project:** Windows 11  
**Target used for testing:** QNX Neutrino 8.0 running in QEMU  
**Hackathon track:** Automotive & Mobility — QNX Global Hackathon 2026

> AutoShield is an educational QNX prototype. It demonstrates system-resource monitoring, a separate UDP vehicle-telemetry simulator and receiver, threshold-based vehicle fault classification, persistent telemetry communication-state events, process supervision, heartbeat-based IPC, automatic monitor restart, recovery logging, and reporting. It is not a production automotive safety system.

---

## Table of contents

1. [What is AutoShield?](#1-what-is-autoshield)
2. [Features](#2-features)
3. [How the system works](#3-how-the-system-works)
4. [Repository structure](#4-repository-structure)
5. [Requirements](#5-requirements)
6. [Install the development tools](#6-install-the-development-tools)
7. [Get the source code](#7-get-the-source-code)
8. [Prepare a QNX target](#8-prepare-a-qnx-target)
9. [Build AutoShield](#9-build-autoshield)
10. [Deploy the programs to QNX](#10-deploy-the-programs-to-qnx)
11. [Run AutoShield](#11-run-autoshield)
12. [Test automatic recovery](#12-test-automatic-recovery)
13. [Generate analytics and the health report](#13-generate-analytics-and-the-health-report)
14. [Runtime files and log locations](#14-runtime-files-and-log-locations)
15. [Configuration notes](#15-configuration-notes)
16. [Troubleshooting](#16-troubleshooting)
17. [Limitations and safety notes](#17-limitations-and-safety-notes)
18. [Future improvements](#18-future-improvements)
19. [Useful QNX resources](#19-useful-qnx-resources)
20. [Try AutoShield with your own AI assistant](#20-try-autoshield-with-your-own-ai-assistant)

---

## Project team

AutoShield is a team project by:

- **Tanishq Sahu** — [GitHub: Tanishq-sahu31](https://github.com/Tanishq-sahu31)
- **Vaibhavi Girhe** — [GitHub: vaibhavi-004](https://github.com/vaibhavi-004)


## New teammate setup guide

New to AutoShield? See [TEAMMATE_QUICKSTART.md](TEAMMATE_QUICKSTART.md) for a clean-laptop setup path, QNX/QEMU prerequisites, build and deployment commands, runtime steps, test scenarios, and video-recording checklist.

## 1. What is AutoShield?

AutoShield is a QNX-based prototype that monitors selected system resources and simulated vehicle parameters. A separate Supervisor process launches and watches the monitoring process. The monitor sends a heartbeat through a POSIX pipe after each completed monitoring pass. If the monitor exits unexpectedly or stops sending heartbeats within the configured timeout, the Supervisor attempts to restart it.

The project also writes a health snapshot and recovery-event log. Two small command-line utilities read those files:

- **Recovery Analytics** counts selected event types in the recovery log.
- **Unified Health Report** displays the latest saved health states together with historical recovery-event counts.

The project was developed and demonstrated on a QNX Neutrino 8.0 x86_64 target running in QEMU. It can be adapted to another compatible QNX 8.0 x86_64 target, subject to the configuration notes below.

## 2. Features

### System monitoring

- CPU utilization and per-CPU information.
- Memory usage.
- Disk utilization.
- Process and thread information.
- QNX system information.

### Simulated automotive telemetry

- Engine temperature.
- Coolant temperature.
- Battery voltage.
- Oil pressure.
- Vehicle speed.

The separate `vehicle_simulator` program sends predefined telemetry scenarios over localhost UDP. Select `normal`, `warning`, `battery`, `critical`, or `cycle` to demonstrate healthy, warning, and critical conditions without physical sensors.

### Fault detection and logging

- System resource threshold analysis.
- Vehicle parameter threshold analysis for engine temperature, coolant temperature, battery voltage, and oil pressure.
- Telemetry message validation (format, sequence, finite values, and configured bounds).
- Persistent telemetry communication-state tracking and transition logging.
- Health severity classification.
- Vehicle fault-state tracking, including new faults, severity escalation, and recovery events.
- Persistent vehicle fault logging.

### Process supervision and recovery

- A dedicated Supervisor process.
- Parent/child process management using POSIX process APIs.
- POSIX pipe-based heartbeat communication.
- Child process termination detection using `waitpid()`.
- Heartbeat timeout detection.
- Automatic monitor restart.
- Maximum of three restart attempts per Supervisor session.

### Recovery analytics and unified reporting

- Counts monitor launches, terminations, restart events, heartbeat timeouts, restart-limit events, and Supervisor shutdown events.
- Reads the most recently saved health snapshot.
- Displays CPU, memory, disk, and simulated vehicle health states.

## 3. How the system works

1. Start `vehicle_simulator` on the QNX target. It generates vehicle measurements and sends UDP datagrams to `127.0.0.1:46000` every two seconds.
2. The Supervisor creates a POSIX pipe and launches `autoshield_monitor` as a child process.
3. The monitor collects QNX system information and resource measurements.
4. The telemetry receiver binds to localhost UDP port `46000`, receives one datagram, and validates its format, sequence number, finite numeric values, and configured input ranges.
5. The monitor classifies engine-temperature, coolant-temperature, battery-voltage, and oil-pressure conditions, then saves the latest health snapshot.
6. The monitor persists whether telemetry is available and appends `TELEMETRY_LOST` or `TELEMETRY_RESTORED` when the communication state changes.
7. After a completed monitoring pass, the monitor writes a one-byte heartbeat to the Supervisor's pipe.
8. The Supervisor checks the child process and reads heartbeat data. If the child exits or the heartbeat timeout is reached, it records the event and attempts recovery.
9. The Supervisor launches a replacement monitor, subject to the restart limit.
10. Recovery Analytics and the Unified Health Report read the saved recovery log and health snapshot.

### Recovery settings in this version

| Setting | Value |
|---|---:|
| Maximum restart attempts per Supervisor session | 3 |
| Heartbeat timeout | 15 seconds |
| Initial startup grace period | 30 seconds |
| Delay before a restart attempt | 2 seconds |
| Monitor loop delay after a completed scan | 2 seconds |

The heartbeat is sent **after** a monitoring pass completes. It is not an independent background heartbeat thread.

### Architecture

![AutoShield architecture](asset/autoshield-architecture.png)

See [ARCHITECTURE.md](ARCHITECTURE.md) for the component and data-flow description.

## 4. Repository structure

```text
AutoShield-QNX/
├── .gitignore
├── README.md
├── ARCHITECTURE.md
├── asset/
│   └── autoshield-architecture.png
└── src/
    ├── autoshield.c
    ├── system_monitor.c
    ├── system_monitor.h
    ├── autoshield_supervisor.c
    ├── vehicle_simulator.c
    ├── vehicle_telemetry.h
    ├── vehicle_telemetry_receiver.c
    ├── autoshield_worker.c
    ├── recovery_manager.c
    ├── fault_analytics.c
    ├── recovery_analytics.c
    └── autoshield_report.c
```

The integrated runtime flow uses `autoshield_supervisor.c` to launch `autoshield_monitor`, which is built from `autoshield.c`, `system_monitor.c`, and `vehicle_telemetry_receiver.c`. The separate `vehicle_simulator.c` program sends test telemetry to the monitor over localhost UDP.

The files `autoshield_worker.c` and `recovery_manager.c` are earlier standalone recovery experiments. They are included as development/reference code; they are not launched by the integrated Supervisor workflow described in this guide. `fault_analytics.c` is also a separate utility and is not required for the main run sequence below.

## 5. Requirements

### Development host

You need a supported 64-bit Windows or Linux development host. This guide gives the tested Windows 11 workflow, with Ubuntu on WSL used for SSH/SCP file transfer.

Required tools:

- Git.
- QNX Software Center.
- A valid QNX SDP 8.0 license and QNX SDP 8.0 installation.
- QNX `qcc` compiler targeting x86_64.
- QEMU or another supported way to boot a QNX 8.0 x86_64 target.
- SSH/SCP client for transferring executables to the QNX target.
- Network connectivity between the development host and QNX target.

### QNX target

The target must:

- Boot QNX Neutrino 8.0 for x86_64.
- Be reachable from the development host over the network.
- Provide a working shell.
- Provide a user account that can write to its home directory.
- Have SSH/SCP server access enabled if you use the transfer commands in this guide.

### Important architecture match

The build command in this README uses:

```text
-Vgcc_ntox86_64
```

This creates an x86_64 QNX target executable. It is not an ARM executable. For a different target architecture, select the matching QNX compiler target and rebuild the programs.

## 6. Install the development tools

### 6.1 Create or sign in to a myQNX account

1. Open the official [QNX website](https://www.qnx.com/).
2. Create or sign in to your myQNX account.
3. Obtain and activate a QNX SDP 8.0 license that permits your intended use.
4. Check the terms of the license before downloading or redistributing QNX software.

A QNX license is separate from this project's source code. This repository does not include QNX installers, licensed packages, target images, or license credentials.

### 6.2 Install QNX Software Center

1. Sign in to your myQNX account.
2. Open the official [QNX Software Center download page](https://www.qnx.com/download/group.html?programid=29178).
3. Download the installer for your development host (Windows or Linux).
4. Run the installer and follow its instructions.
5. Launch QNX Software Center and sign in with your myQNX account.

### 6.3 Install QNX SDP 8.0

In QNX Software Center:

1. Choose **Add Installation**.
2. Select **QNX Software Development Platform 8.0**.
3. Follow the installation wizard.
4. Accept the applicable license terms.
5. Select the required x86_64 development and target components.
6. Complete the installation and note the installation directory.

The exact package choices and installation paths can vary with the QNX Software Center release and license.

Official installation guide: [QNX SDP 8.0 — Install the development host](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.quickstart/topic/install_host.html).

### 6.4 Verify that the compiler is available

On Windows, open the QNX-enabled command prompt or terminal configured by your QNX SDP installation. If your installation requires an environment setup script, run the setup procedure documented for that installation first.

Run:

```cmd
qcc -V
```

The compiler should print its available target variants. Confirm that an x86_64 GCC target similar to `gcc_ntox86_64` is listed.

If Windows reports that `qcc` is not recognized, the QNX compiler environment has not been configured in that terminal. Open the QNX-provided command prompt or follow the environment setup instructions for your installed SDP. Do not guess a QNX installation path; it differs between machines.

### 6.5 Install Git

Download Git for Windows from [git-scm.com](https://git-scm.com/downloads), install it, then open CMD and verify:

```cmd
git --version
```

### 6.6 Install Ubuntu on WSL for file transfer (Windows workflow)

The tested workflow used Ubuntu on WSL to run `scp`.

If WSL and Ubuntu are not already installed, open Windows PowerShell as Administrator and run:

```powershell
wsl --install -d Ubuntu-24.04
```

Restart Windows if prompted, launch Ubuntu, and create the Linux username/password requested by the installer.

Inside Ubuntu, install the SSH client:

```bash
sudo apt update
sudo apt install -y openssh-client
```

Verify:

```bash
ssh -V
scp
```

You can use another SSH/SCP client if preferred; WSL is not mandatory.

## 7. Get the source code

Open CMD or PowerShell and choose a directory where you want the project.

For example:

```cmd
cd /d D:\
git clone https://github.com/Tanishq-sahu31/AutoShield-QNX.git
cd AutoShield-QNX
```

Verify the files:

```cmd
dir
dir src
dir asset
```

Expected top-level files include `README.md`, `ARCHITECTURE.md`, `.gitignore`, `src`, and `asset`.

If Git is not installed, you can use GitHub's **Code → Download ZIP** option, extract the ZIP, and continue from the extracted project directory. Git is recommended for updates.

## 8. Prepare a QNX target

AutoShield is not a Windows application. The C programs must be cross-compiled for QNX and executed on a QNX target.

You can use:

- A QNX x86_64 virtual machine running under QEMU; or
- A compatible physical QNX x86_64 target.

For a virtual target, install and use the QNX-supported VM/QEMU workflow documented for your QNX SDP and target image. The precise QEMU launch command depends on the image, BSP, networking mode, and VM configuration you select; this repository does not include a universal QEMU disk image or boot command.

### 8.1 Boot and log in to QNX

Boot your QNX 8.0 x86_64 target and log in using an account on that target.

The commands below use these example values:

| Variable | Example used during project testing | Replace with |
|---|---|---|
| QNX username | `qnxuser` | Your QNX account |
| QNX IP address | `192.168.122.242` | Your target's reachable IP |
| QNX home directory | `/home/qnxuser` | Your account's home directory |

Do not assume these example credentials or IP address exist on your machine. Use your own target account and network configuration.

On the QNX shell, check the network configuration using the utilities available in your QNX image. Confirm the target IP address and that it is reachable from the host.

From Ubuntu/WSL, test SSH connectivity:

```bash
ssh <QNX_USERNAME>@<QNX_IP>
```

Example:

```bash
ssh qnxuser@192.168.122.242
```

Accept the host key only if you recognize and trust the target, then authenticate using your own QNX account credentials. Never put a password in a command, source file, README, or public Git repository.

If SSH cannot connect, verify that the QNX target has an SSH server installed and running, that the network is reachable, and that the configured firewall/network mode allows the connection. The exact service-start procedure depends on the QNX image.

### 8.2 Prepare the application directory

After logging in to QNX:

```sh
mkdir -p /home/<QNX_USERNAME>
cd /home/<QNX_USERNAME>
```

For the example account:

```sh
mkdir -p /home/qnxuser
cd /home/qnxuser
```

**Important:** The current source code contains absolute paths using `/home/qnxuser`. If you use a different account, follow [Configuration notes](#15-configuration-notes) and update those paths before building.

## 9. Build AutoShield

Open the QNX-enabled Windows CMD terminal.

Move into the source directory:

```cmd
cd /d D:\AutoShield-QNX\src
```

If you cloned the repository to a different location, replace the path with your actual project directory.

### 9.1 Build the monitoring application

`autoshield_monitor` is built from the monitor entry point and system-monitor implementation:

```cmd
qcc -Vgcc_ntox86_64 -Wall -Wextra -o autoshield_monitor autoshield.c system_monitor.c vehicle_telemetry_receiver.c -lsocket -lm
```

The `-lsocket` and `-lm` libraries provide the QNX socket and math functions used by the telemetry receiver.

### 9.2 Build the vehicle simulator

The simulator sends local UDP telemetry to the receiver. It does not require physical sensors or a CAN interface.

```cmd
qcc -Vgcc_ntox86_64 -Wall -Wextra -o vehicle_simulator vehicle_simulator.c -lsocket
```

### 9.3 Build the Supervisor

```cmd
qcc -Vgcc_ntox86_64 -Wall -Wextra -o autoshield_supervisor autoshield_supervisor.c
```

### 9.4 Build Recovery Analytics

```cmd
qcc -Vgcc_ntox86_64 -Wall -Wextra -o recovery_analytics recovery_analytics.c
```

### 9.5 Build the Unified Health Report

```cmd
qcc -Vgcc_ntox86_64 -Wall -Wextra -o autoshield_report autoshield_report.c
```

### 9.6 Optional standalone development utilities

These are included as separate source files. They are not required for the integrated run sequence:

```cmd
qcc -Vgcc_ntox86_64 -Wall -Wextra -o autoshield_worker autoshield_worker.c
qcc -Vgcc_ntox86_64 -Wall -Wextra -o recovery_manager recovery_manager.c
qcc -Vgcc_ntox86_64 -Wall -Wextra -o fault_analytics fault_analytics.c
```

### 9.7 Check build outputs

Run:

```cmd
dir autoshield_monitor
dir vehicle_simulator
dir autoshield_supervisor
dir recovery_analytics
dir autoshield_report
```

If the compiler reports an error, stop and resolve it before transferring files. Warnings should also be reviewed; do not assume every warning is harmless.

## 10. Deploy the programs to QNX

The examples below use Ubuntu/WSL and the Windows project folder `D:\AutoShield-QNX`.

In Ubuntu/WSL, the Windows D: drive is normally mounted at `/mnt/d`.

Open Ubuntu and run:

```bash
cd /mnt/d/AutoShield-QNX/src
```

Check that the five required compiled files exist:

```bash
ls -l autoshield_monitor vehicle_simulator autoshield_supervisor recovery_analytics autoshield_report
```

Transfer them to your QNX target. Replace the username and IP with your own:

```bash
scp autoshield_monitor <QNX_USERNAME>@<QNX_IP>:/home/<QNX_USERNAME>/
scp vehicle_simulator <QNX_USERNAME>@<QNX_IP>:/home/<QNX_USERNAME>/
scp autoshield_supervisor <QNX_USERNAME>@<QNX_IP>:/home/<QNX_USERNAME>/
scp recovery_analytics <QNX_USERNAME>@<QNX_IP>:/home/<QNX_USERNAME>/
scp autoshield_report <QNX_USERNAME>@<QNX_IP>:/home/<QNX_USERNAME>/
```

Example for the test environment:

```bash
scp autoshield_monitor qnxuser@192.168.122.242:/home/qnxuser/
scp vehicle_simulator qnxuser@192.168.122.242:/home/qnxuser/
scp autoshield_supervisor qnxuser@192.168.122.242:/home/qnxuser/
scp recovery_analytics qnxuser@192.168.122.242:/home/qnxuser/
scp autoshield_report qnxuser@192.168.122.242:/home/qnxuser/
```

Log in to QNX:

```bash
ssh <QNX_USERNAME>@<QNX_IP>
```

On QNX, make the programs executable:

```sh
cd /home/<QNX_USERNAME>
chmod +x autoshield_monitor vehicle_simulator autoshield_supervisor recovery_analytics autoshield_report
```

Example:

```sh
cd /home/qnxuser
chmod +x autoshield_monitor vehicle_simulator autoshield_supervisor recovery_analytics autoshield_report
```

Verify that the files arrived:

```sh
ls -l
```

## 11. Run AutoShield

### 11.1 Start the vehicle simulator

Open a QNX shell session and run the simulator first:

```sh
cd /home/<QNX_USERNAME>
./vehicle_simulator cycle
```

Example:

```sh
cd /home/qnxuser
./vehicle_simulator cycle
```

Available fixed scenarios are `normal`, `warning`, `battery`, and `critical`. The `cycle` mode rotates through all four scenarios. Leave this simulator session running. The sender and receiver run on the same QNX target and communicate over localhost UDP port `46000`.

### 11.2 Start the Supervisor

Open a second QNX shell session and run:

```sh
cd /home/<QNX_USERNAME>
./autoshield_supervisor
```

Example:

```sh
cd /home/qnxuser
./autoshield_supervisor
```

Keep this terminal open. The Supervisor launches the monitor child process. The monitor prints system information, resource utilization, received vehicle telemetry, fault classification, health status, and heartbeat messages.

Expected message patterns include:

```text
[AUTOSHIELD] ... SYSTEM MONITOR ...
[MONITOR] Supervisor heartbeat sent.
[SUPERVISOR] Received 1 heartbeat(s).
```

The exact output and health values vary by target and by simulated telemetry scenario.

### 11.3 Open another QNX terminal/session

Keep the simulator and Supervisor sessions running. Open a third QNX shell session (or another SSH connection) to run the reporting utilities.

For example, from another Ubuntu terminal:

```bash
ssh <QNX_USERNAME>@<QNX_IP>
```

Then:

```sh
cd /home/<QNX_USERNAME>
```

### 11.4 Check running processes

On QNX, run:

```sh
pidin ar
```

Look for the Supervisor and its monitor child process. The exact formatting of `pidin` output depends on the QNX image.

## 12. Test automatic recovery

Only perform this controlled crash test on your own AutoShield test instance. Do not terminate unrelated system processes.

### 12.1 Identify the monitor PID

Run:

```sh
pidin ar
```

Find the process launched as `autoshield_monitor`. Record its PID. Also identify the Supervisor PID so you do not accidentally terminate it.

### 12.2 Terminate only the monitor process

Use the actual monitor PID from your process listing:

```sh
kill -9 <MONITOR_PID>
```

Do **not** substitute the Supervisor PID.

### 12.3 Observe recovery

Return to the Supervisor terminal. It should detect the child process termination, record the event, wait briefly, and attempt to launch a replacement monitor.

Run `pidin ar` again in the second terminal. The new monitor should have a different PID, while the Supervisor should remain running.

The recovery log should contain event names similar to:

```text
MONITOR_PROCESS_TERMINATED
MONITOR_RESTART_INITIATED
MONITOR_STARTED
```

The restart counter is limited to three attempts per Supervisor session. If the limit is reached, the Supervisor records the event and stops attempting further restarts in that session.


### 12.4 Test vehicle telemetry scenarios and communication transitions

Run the simulator in one QNX session and the monitor or Supervisor-managed monitor in another.

| Simulator mode | Demonstration expectation |
|---|---|
| `normal` | Vehicle health HEALTHY |
| `warning` | Engine and coolant warnings; vehicle health WARNING |
| `battery` | Battery-voltage and oil-pressure warnings; vehicle health WARNING |
| `critical` | Multiple critical faults; vehicle health CRITICAL |
| `cycle` | Rotates through the four scenarios |

To test telemetry communication transitions:

1. Stop the simulator with Ctrl+C while the monitor is waiting for a datagram.
2. Allow the receiver's five-second timeout to occur. The monitor should classify telemetry as unavailable and persist state `0`.
3. Inspect `/home/qnxuser/autoshield_telemetry_events.log` for `TELEMETRY_LOST`.
4. Restart the simulator, then run the monitor again. A successful telemetry receive after a persisted unavailable state should save state `1` and append `TELEMETRY_RESTORED`.

Example inspection commands:

```sh
cat /home/qnxuser/autoshield_telemetry_state.txt
cat /home/qnxuser/autoshield_telemetry_events.log
```

These events record communication availability transitions. They do not mean that a physical vehicle fault was repaired.

### 12.5 Test results and restart-limit note

The following scenarios were demonstrated on QNX Neutrino 8.0 x86_64 in QEMU:

| Test | Observed result |
|---|---|
| Normal telemetry | HEALTHY |
| Warning telemetry | WARNING; two active faults |
| Battery scenario | WARNING; two active faults |
| Critical telemetry | CRITICAL; four active faults |
| Simulator stopped | Five-second receive timeout; vehicle status CRITICAL; state file saved as `0`; `TELEMETRY_LOST` logged |
| Simulator restored | State file saved as `1`; `TELEMETRY_RESTORED` logged |
| Monitor process terminated | Supervisor remained running and launched a replacement monitor with a different PID |
| Heartbeat | Monitor heartbeat and Supervisor receipt observed |

The Supervisor source implements a limit of three restart attempts per session. The repeated-failure test that reaches `MAX_RESTART_LIMIT_REACHED` was not completed in the latest test session, so treat that behavior as implemented but not yet verified.

### 12.5 Stop AutoShield

Use **Ctrl+C** in the Supervisor terminal for a normal shutdown. Do not use a broad process-kill command that could terminate unrelated processes.

## 13. Generate analytics and the health report

After the monitor has completed at least one scan and the Supervisor has created its recovery log, run the following commands in the second QNX session.

### Recovery Analytics

```sh
cd /home/<QNX_USERNAME>
./recovery_analytics
```

This utility reads:

```text
/home/<QNX_USERNAME>/autoshield_recovery.log
```

It prints counts for the event types recognized by the analytics program.

### Unified Health Report

```sh
./autoshield_report
```

The report reads:

```text
/home/<QNX_USERNAME>/autoshield_health.txt
/home/<QNX_USERNAME>/autoshield_recovery.log
```

The health snapshot contains four numeric states in this order:

```text
CPU_STATUS MEMORY_STATUS DISK_STATUS VEHICLE_STATUS
```

The report maps the stored values to health labels and prints the recovery-event counts.

**Run the monitor before generating the report.** If no health snapshot exists yet, the report will tell you that it is unavailable. The report uses the latest saved snapshot; it is not a live dashboard.

## 14. Runtime files and log locations

With the default `qnxuser` configuration, AutoShield writes:

| File | Purpose |
|---|---|
| `/home/qnxuser/autoshield_health.txt` | Latest CPU, memory, disk, and vehicle health state |
| `/home/qnxuser/autoshield_recovery.log` | Supervisor launch, termination, restart, timeout, limit, and shutdown events |
| `/home/qnxuser/autoshield_faults.log` | Simulated vehicle fault and recovery events |
| `/home/qnxuser/autoshield_telemetry_state.txt` | Persisted telemetry availability state: `0` unavailable, `1` available |
| `/home/qnxuser/autoshield_telemetry_events.log` | Timestamped telemetry-loss and telemetry-restoration transitions |

Inspect the files on QNX:

```sh
cat /home/qnxuser/autoshield_health.txt
cat /home/qnxuser/autoshield_recovery.log
cat /home/qnxuser/autoshield_faults.log
cat /home/qnxuser/autoshield_telemetry_state.txt
cat /home/qnxuser/autoshield_telemetry_events.log
```

The fault log is written by the system-monitor implementation. The recovery analytics utility reads the recovery log, not the vehicle fault log.

## 15. Configuration notes

The checked-in source currently assumes the QNX account name `qnxuser` and the following absolute paths:

- Supervisor monitor executable: `/home/qnxuser/autoshield_monitor`
- Supervisor recovery log: `/home/qnxuser/autoshield_recovery.log`
- Health snapshot: `/home/qnxuser/autoshield_health.txt`
- Vehicle fault log: `/home/qnxuser/autoshield_faults.log`
- Telemetry state file: `/home/qnxuser/autoshield_telemetry_state.txt`
- Telemetry transition log: `/home/qnxuser/autoshield_telemetry_events.log`

These paths are defined in more than one source file. If your QNX username or home directory differs:

1. Search the source tree for `/home/qnxuser`.
2. Replace each occurrence with the correct absolute path for your QNX account.
3. Rebuild the monitor and any executable that contains one of the changed paths (at minimum the monitor and Supervisor; rebuild the reporting tools as well if their source paths are changed).
4. Transfer the rebuilt executables to the matching target paths.
5. Run the Supervisor and reporting tools again.

For example, if your QNX home directory is `/home/alex`, update the paths consistently to `/home/alex/...`.

The Supervisor also uses the fixed monitor path:

```c
#define MONITOR_PATH "/home/qnxuser/autoshield_monitor"
```

That path must point to the exact location where you deploy the monitor executable.

Do not change only one path: the Supervisor, monitor, analytics, and report must agree on the runtime file locations.

## 16. Troubleshooting

### Problem: `qcc` is not recognized on Windows

**Cause:** The current terminal does not have the QNX SDP compiler environment configured.

**Try:**
1. Open the QNX-provided command prompt or terminal.
2. Confirm QNX SDP 8.0 is installed.
3. Follow the environment setup procedure for your installation.
4. Run `qcc -V` and verify the x86_64 target is listed.

### Problem: Compiler says the target variant is unavailable

**Cause:** The installed toolchain may not include the requested target architecture or the wrong SDP environment is active.

**Try:**
1. Run `qcc -V`.
2. Check that `gcc_ntox86_64` is listed.
3. Install the appropriate QNX SDP 8.0 x86_64 components or choose the correct target variant.
4. Rebuild the application.

### Problem: SSH or SCP cannot connect to QNX

**Check:**
- QNX is booted and network-configured.
- You are using the correct target IP.
- The host and target can reach each other.
- An SSH server is installed and running on the QNX image.
- The account name and home directory are correct.
- The target network/firewall configuration permits SSH.

Test with:

```bash
ssh <QNX_USERNAME>@<QNX_IP>
```

Do not troubleshoot by exposing SSH passwords in scripts or command history.

### Problem: `scp` says the local file does not exist

Make sure you are in the directory containing the freshly built executables:

```bash
cd /mnt/d/AutoShield-QNX/src
ls -l
```

If you cloned the repository somewhere else, adjust the path.

### Problem: Supervisor says it cannot execute the monitor

**Common causes:**
- `autoshield_monitor` was not copied to the expected path.
- The executable permission is missing.
- The monitor was built for a different CPU architecture.
- The hard-coded `MONITOR_PATH` does not match the deployment path.

On QNX, check:

```sh
ls -l /home/<QNX_USERNAME>/autoshield_monitor
file /home/<QNX_USERNAME>/autoshield_monitor
```

If `file` is not available in your QNX image, inspect the file using the tools available there. Rebuild for the target architecture if necessary.

### Problem: Supervisor starts but no heartbeat appears

**Check:**
- The monitor process is still running.
- The monitor completed a monitoring pass.
- The pipe file descriptor was passed to the child by the Supervisor.
- The monitor executable is the one built from the repository's `autoshield.c` and `system_monitor.c`.
- No startup or runtime error is printed by the monitor.

The heartbeat is sent after each completed scan, so it will not be sent while a scan is still running.

### Problem: Recovery Analytics cannot open the recovery log

Run the Supervisor first. It creates/appends to the recovery log at the configured path. Check that the directory exists and the QNX account can write to it.

### Problem: Unified Health Report says the snapshot is unavailable

Run AutoShield and allow at least one monitoring pass to complete. Then check:

```sh
cat /home/<QNX_USERNAME>/autoshield_health.txt
```

If you changed the account path, confirm that the monitor and report use the same path.

### Problem: Report shows UNKNOWN or an unexpected health state

The report reads the latest saved snapshot. A missing, stale, or invalid snapshot can produce unavailable or unexpected output. Run the monitor again, then regenerate the report. Vehicle health can vary because the telemetry simulator rotates through scenarios.

### Problem: A command shown here is unavailable on your QNX image

QNX images can include different sets of utilities. Use the equivalent tool available in your image, or install/configure the required service or utility according to the image/BSP documentation. Do not assume every GNU/Linux command exists on QNX.

## 17. Limitations and safety notes

- Automotive telemetry is generated by a separate simulator and sent to the receiver over localhost UDP port `46000`. The project does not currently read physical sensors or a CAN bus.
- The Supervisor monitors the AutoShield monitoring process only. It does not supervise actual vehicle ECUs or safety-critical automotive services.
- The heartbeat is emitted after each completed monitoring pass; it is not an independent watchdog thread.
- The telemetry receiver stores its last accepted sequence number in process memory only. That counter resets when the monitor process restarts.
- The monitor consumes one UDP datagram per pass and does not currently enforce a timestamp-based freshness limit or drain the receive queue before processing.
- The health report reads the latest saved snapshot rather than a live data stream.
- Recovery Analytics counts historical event records. It does not fully correlate every restart attempt with a verified recovery or calculate a production reliability rate.
- The project was tested in a QEMU-based QNX Neutrino 8.0 x86_64 environment, not validated on physical automotive hardware.
- Thresholds and simulated vehicle values are for demonstration and must not be treated as real vehicle operating limits.
- This prototype is not certified, safety-rated, or suitable for controlling a real vehicle.

Use this project for learning, experimentation, and demonstration only. Do not connect it to or rely on it for real vehicle control or safety decisions.

## 18. Future improvements

- Real sensor or CAN-bus input through an appropriate target/BSP.
- Monitoring of selected external services.
- More robust heartbeat design independent of scan duration.
- Configurable paths and thresholds.
- Structured recovery-event records and event correlation.
- Verified recovery outcomes and meaningful reliability metrics.
- Live dashboard and remote reporting.
- Additional failure-injection and stress tests.
- Testing on supported physical target hardware.

## 19. Useful QNX resources

- [QNX official website](https://www.qnx.com/)
- [QNX SDP 8.0 installation guide](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.quickstart/topic/install_host.html)
- [QNX Software Center download](https://www.qnx.com/download/group.html?programid=29178)
- [QNX SDP 8.0 requirements](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.quickstart/topic/requirements.html)
- [QNX Everywhere](https://qnx.software/)
- [Git documentation](https://git-scm.com/doc)

Always check the official QNX documentation and your license terms for the latest installation, supported-host, and target-image information.

## 20. Try AutoShield with your own AI assistant

Want to understand the project, set it up on your own machine, or extend it? Copy the prompt below into ChatGPT or another AI assistant. Attach or link this repository and ask the assistant to guide you interactively.

```text
Act as my senior QNX systems programming mentor and guide me through the
AutoShield project.

Repository:
https://github.com/Tanishq-sahu31/AutoShield-QNX

Project:
AutoShield is a C-based QNX Neutrino 8.0 x86_64 prototype. It monitors
system resources, simulates automotive telemetry, detects health
conditions, and uses a Supervisor process with POSIX pipe heartbeats
to detect monitor termination or heartbeat timeout and restart the
monitor. It also writes a health snapshot and recovery log, which are
read by separate analytics and reporting programs.

My goal:
I want to install the required tools, build the source, deploy it to a
QNX 8.0 x86_64 target (QEMU is acceptable), run it, understand every
component, reproduce the recovery test, and then learn how to improve it.

Rules for teaching:
1. First inspect the actual repository files. Do not assume code or
   features that are not present.
2. Ask me what host OS, QNX SDP version, target architecture, QNX target
   type, and available tools I have. Do not ask me to share passwords,
   license keys, private keys, or other secrets.
3. Give instructions for my actual environment. Clearly distinguish
   Windows CMD/PowerShell, WSL/Ubuntu, and the QNX target shell.
4. Explain what each command does and which terminal must run it in.
5. Work one milestone at a time. Wait for my output before moving on.
6. When code changes are required, explain the reason and provide a
   complete, consistent replacement file when practical. Do not invent
   APIs or pretend untested code has been executed.
7. Preserve the project's limitations: automotive telemetry is
   simulated; the Supervisor supervises AutoShield's monitor process,
   not real vehicle ECUs; the report reads a saved snapshot; analytics
   counts historical events.
8. Help me troubleshoot from the exact compiler output, terminal logs,
   and process listings I provide.
9. Never tell me to kill an unknown process. Have me identify the
   correct AutoShield monitor PID first.
10. Do not claim that the prototype is production-ready or safe for
    real vehicle control.

Start by inspecting the repository and explaining the architecture in
beginner-friendly language. Then guide me through installation,
compilation, deployment, execution, testing, and possible improvements.
```

---

## License

The AutoShield source code and accompanying documentation in this repository are released under the [MIT License](LICENSE).

The MIT License permits use, copying, modification, distribution, sublicensing, and sale, provided the copyright and permission notice are retained. The software is provided without warranty; see the [full license text](LICENSE).

This license applies to the AutoShield project materials authored for this repository. It does not grant rights to QNX SDP, QNX operating-system components, QNX images, third-party libraries, or other separately licensed materials. Those remain subject to their respective license terms.

---

**AutoShield — Monitor. Detect. Recover.**
