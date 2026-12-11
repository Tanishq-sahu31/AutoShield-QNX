# AutoShield — Teammate Setup and Demo Guide

This guide is for a teammate who has not previously built or run AutoShield. It assumes a 64-bit Windows 11 laptop and a QNX Neutrino 8.0 x86_64 target running in QEMU.

> Important: cloning this repository gives you the AutoShield source code and documentation. It does **not** include QNX SDP installers, QNX license files, a QNX target image, or a preconfigured QEMU virtual machine. Obtain the QNX developer tools and target image using your own myQNX account and the official QNX Everywhere process. Do not share license credentials or redistribute QNX images unless their license explicitly permits it.

## 1. What you need to install

On your own laptop, prepare:

1. Windows 11 on a supported x86_64 PC.
2. A personal myQNX account and a QNX SDP 8.0 license accepted/deployed to that account.
3. QNX Software Center and QNX SDP 8.0 with the x86_64 GCC target toolchain.
4. A QNX Neutrino 8.0 x86_64 QEMU target image. Use the QNX Everywhere Quick Start Target Image (QSTI) or the documented QEMU target workflow.
5. QEMU. If following the team's tested Windows + Ubuntu/WSL workflow, install Ubuntu on WSL and the QEMU/SSH client packages required by the QNX image setup.
6. Git for Windows and an SSH/SCP client.

Official resources:

- QNX Everywhere and non-commercial developer access: https://qnx.software/en/developers/get-started/qnx-everywhere
- QNX SDP 8.0 host installation guide: https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.quickstart/topic/install_host.html
- QNX SDP 8.0 requirements: https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.quickstart/topic/requirements.html
- QNX QEMU / Quick Start Target Image introduction: https://qnx.com/developers/docs/qnxeverywhere/introduction.html

The hackathon rules identify QNX Everywhere as the free route to the required QNX SDP 8.0 developer tools. Each teammate should use their own account and accept the license terms that apply to them.

## 2. Get the AutoShield source

Open Windows CMD:

```cmd
cd /d C:\
git clone https://github.com/Tanishq-sahu31/AutoShield-QNX.git
cd AutoShield-QNX
```

The repository's `main` branch contains the merged vehicle telemetry implementation, updated README, architecture guide, and MIT License.

## 3. Prepare the QNX build environment

Find the QNX SDP installation directory on your laptop. Open a **QNX-enabled Windows CMD** and initialize the toolchain environment. The path below is a placeholder; use the actual location shown by your QNX Software Center installation:

```cmd
call "C:\YOUR\QNX\INSTALLATION\QNX_SDP80\qnxsdp-env.bat"
```

Then move into the source directory. For the example clone path above:

```cmd
cd /d C:\AutoShield-QNX\src
```

Build the five programs:

```cmd
qcc -Vgcc_ntox86_64 -Wall -Wextra -o autoshield_monitor autoshield.c system_monitor.c vehicle_telemetry_receiver.c -lsocket -lm
qcc -Vgcc_ntox86_64 -Wall -Wextra -o vehicle_simulator vehicle_simulator.c -lsocket
qcc -Vgcc_ntox86_64 -Wall -Wextra -o autoshield_supervisor autoshield_supervisor.c
qcc -Vgcc_ntox86_64 -Wall -Wextra -o recovery_analytics recovery_analytics.c
qcc -Vgcc_ntox86_64 -Wall -Wextra -o autoshield_report autoshield_report.c
```

These commands create QNX x86_64 executables. Building them on Windows does not make them Windows programs; they must run on the QNX target.

## 4. Boot the QNX QEMU target

Follow the official QNX QEMU/QSTI setup instructions for the target image you downloaded. Boot QNX and log in to its shell.

AutoShield's current source has these paths compiled into it:

- `/home/qnxuser/autoshield_monitor`
- `/home/qnxuser/autoshield_supervisor` (the supervisor executable is launched manually)
- `/home/qnxuser/autoshield_health.txt`
- `/home/qnxuser/autoshield_recovery.log`
- `/home/qnxuser/autoshield_faults.log`
- `/home/qnxuser/autoshield_telemetry_state.txt`
- `/home/qnxuser/autoshield_telemetry_events.log`

The QNX target therefore needs a writable `/home/qnxuser` directory and an account that can write there. The Supervisor also executes the monitor from the hard-coded path `/home/qnxuser/autoshield_monitor`. If your QNX image does not provide this account and directory, either provision that account/directory using the image's documented administration workflow or update all hard-coded paths consistently in the source and rebuild. Do not change only one path.

Find the QNX target's reachable IP address using the network tools available in that image. Confirm SSH is enabled and that the Windows/WSL host can reach the target.

## 5. Transfer the executables to QNX

Use Ubuntu/WSL or another SSH/SCP client. In Ubuntu/WSL, navigate to the Windows source folder. For the example clone path:

```bash
cd /mnt/c/AutoShield-QNX/src
ls -l autoshield_monitor vehicle_simulator autoshield_supervisor recovery_analytics autoshield_report
```

Transfer the five programs. Replace the example IP if your QNX target uses a different address:

```bash
scp autoshield_monitor vehicle_simulator autoshield_supervisor recovery_analytics autoshield_report qnxuser@<QNX_IP>:/home/qnxuser/
```

On the QNX shell:

```sh
cd /home/qnxuser
chmod +x autoshield_monitor vehicle_simulator autoshield_supervisor recovery_analytics autoshield_report
ls -l
```

## 6. Run AutoShield

Use separate QNX shell sessions (for example, separate QEMU terminal/serial sessions or SSH sessions).

**Session 1 — Start the simulator:**

```sh
cd /home/qnxuser
./vehicle_simulator cycle
```

The simulator sends UDP telemetry to `127.0.0.1:46000` every two seconds. Other modes are `normal`, `warning`, `battery`, and `critical`.

**Session 2 — Start the Supervisor:**

```sh
cd /home/qnxuser
./autoshield_supervisor
```

The Supervisor launches the monitor child. Watch this session for monitor output and heartbeat messages.

**Session 3 — Inspect processes and reports:**

```sh
pidin ar
./recovery_analytics
./autoshield_report
cat /home/qnxuser/autoshield_recovery.log
cat /home/qnxuser/autoshield_telemetry_events.log
```

Run analytics and the report after the Supervisor and monitor have created their files.

To stop the simulator, use Ctrl+C in Session 1. To stop AutoShield cleanly, use Ctrl+C in the Supervisor session.

## 7. Reproduce the demonstration scenarios

- `normal`: healthy telemetry.
- `warning`: two warning-level faults (engine and coolant temperature).
- `battery`: two warning-level faults (battery voltage and oil pressure).
- `critical`: four active vehicle faults and CRITICAL vehicle health.
- `cycle`: rotates through the scenarios.

To switch from one fixed simulator mode to another during a long-running demonstration, stop the simulator and restart the simulator **and** the AutoShield monitor/Supervisor so the receiver's in-memory sequence counter is reset. The receiver currently rejects non-increasing sequence numbers, while a fresh simulator process starts its sequence counter again at one.

To show telemetry communication loss/restoration:

1. Stop the simulator.
2. Let the monitor hit the five-second receive timeout.
3. Inspect `/home/qnxuser/autoshield_telemetry_state.txt` (expected `0`) and the event log (expected `TELEMETRY_LOST`).
4. Restart the simulator and rerun the monitor.
5. Inspect the state (expected `1`) and event log (expected `TELEMETRY_RESTORED`).

To show automatic process restart, identify the monitor PID using `pidin ar`, terminate only that monitor process, and confirm that the Supervisor remains running and launches a replacement with a different PID. Never terminate an unknown process or the Supervisor PID.

## 8. Record the hackathon video

The video must be less than three minutes, show the project functioning on the QNX target, be uploaded publicly to YouTube, and avoid third-party trademarks/copyrighted music unless permission is available. Check the official rules before final upload: https://qnx.devpost.com/rules

Vaibhavi can record and present the entire video herself. Tanishq does not need to appear on camera, speak, or record any footage. Use a screen recording of the QNX terminal with Vaibhavi narrating the demonstration.

Suggested under-three-minute sequence:

1. **Opening (10–15 seconds):** Vaibhavi introduces AutoShield and identifies the project as a team submission by Vaibhavi Girhe and Tanishq Sahu.
2. **QNX and system monitoring (25–30 seconds):** Show the QNX 8.0 QEMU target, then CPU, memory, disk, and process monitoring.
3. **Vehicle fault scenarios (35–40 seconds):** Show telemetry and the HEALTHY, WARNING, and CRITICAL classifications.
4. **Telemetry communication (20 seconds):** Show the telemetry timeout, then the `TELEMETRY_LOST` and `TELEMETRY_RESTORED` log entries.
5. **Process recovery (25–30 seconds):** Show the Supervisor detecting a monitor crash and launching a replacement process with a new PID.
6. **Closing (10 seconds):** Show the public GitHub repository and a text-only team credit slide. Tanishq does not need to be shown or heard.

Keep the video below the contest's three-minute limit. Show actual QNX output, use readable terminal text, narrate only what the footage demonstrates, and do not claim physical CAN/sensor integration.

The team is Tanishq Sahu and Vaibhavi Girhe. The submission representative must also add both members through Devpost's team-management flow; a README credit alone does not register a Devpost teammate.

## 9. Troubleshooting checklist

- **`qcc` not found:** initialize the QNX environment in the same Windows CMD using the installed `qnxsdp-env.bat`.
- **Missing x86_64 compiler variant:** verify that the x86_64 GCC target components are installed.
- **SSH/SCP fails:** check the QNX target IP, network mode, SSH service, and credentials.
- **Supervisor cannot execute monitor:** confirm the monitor is at `/home/qnxuser/autoshield_monitor`, executable, and built for QNX x86_64.
- **Permission denied for logs:** verify that `/home/qnxuser` exists and is writable by the QNX account.
- **No telemetry received:** ensure the simulator is running on the same QNX target and is sending to localhost UDP port `46000`.

## 10. Prototype limitations

- Automotive measurements are simulated. There is no physical sensor or CAN-bus integration.
- The Supervisor supervises the AutoShield monitor process, not vehicle ECUs or safety-critical services.
- Heartbeats are sent after monitoring passes complete, not from an independent watchdog thread.
- The telemetry receiver consumes one datagram per pass; its sequence tracking is in-memory and resets when the monitor restarts.
- The health report reads a saved snapshot; recovery analytics counts historical records.
- This is an educational QEMU prototype, not a production or safety-certified automotive system.
