#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <sys/utsname.h>
#include <sys/stat.h>
#include <time.h>
#include <sys/syspage.h>

#include "system_monitor.h"
#include "vehicle_telemetry.h"


/* =========================================
   TELEMETRY COMMUNICATION STATE TRACKING
========================================= */

#define TELEMETRY_STATE_FILE "/home/qnxuser/autoshield_telemetry_state.txt"
#define TELEMETRY_EVENT_LOG  "/home/qnxuser/autoshield_telemetry_events.log"

/*
   Persistent telemetry state:
   -1 = no previous state / first execution
    0 = telemetry unavailable
    1 = telemetry available
*/

static int load_telemetry_state(void)
{
    FILE *file;
    int state = -1;

    file = fopen(TELEMETRY_STATE_FILE, "r");

    if (file == NULL)
        return -1;

    if (fscanf(file, "%d", &state) != 1)
        state = -1;

    fclose(file);

    if (state != 0 && state != 1)
        return -1;

    return state;
}

static void save_telemetry_state(int state)
{
    FILE *file;

    file = fopen(TELEMETRY_STATE_FILE, "w");

    if (file == NULL)
    {
        perror("[TELEMETRY] Unable to save communication state");
        return;
    }

    fprintf(file, "%d\n", state);
    fclose(file);
}

static void log_telemetry_event(const char *event)
{
    FILE *file;
    time_t current_time;

    current_time = time(NULL);

    file = fopen(TELEMETRY_EVENT_LOG, "a");

    if (file == NULL)
    {
        perror("[TELEMETRY] Unable to open communication event log");
        return;
    }

    fprintf(file, "[%ld] %s\n", (long)current_time, event);
    fclose(file);

    printf("\n[TELEMETRY EVENT] %s\n", event);
}



/* -----------------------------------------
   MEMORY INFORMATION
----------------------------------------- */

static uint64_t get_total_memory(void)
{
    const char *strings;
    struct asinfo_entry *entries;

    uint64_t total_memory = 0;

    size_t count;
    size_t i;

    strings = SYSPAGE_ENTRY(strings)->data;

    entries = SYSPAGE_ENTRY(asinfo);

    count = SYSPAGE_ENTRY_SIZE(asinfo)
            / sizeof(struct asinfo_entry);

    for (i = 0; i < count; i++)
    {
        if (strcmp(strings + entries[i].name, "ram") == 0)
        {
            total_memory +=
                entries[i].end - entries[i].start + 1;
        }
    }

    return total_memory;
}


/* -----------------------------------------
   AVAILABLE MEMORY
----------------------------------------- */

static int get_available_memory(uint64_t *available)
{
    struct stat memory_info;

    /*
     * On QNX, the size reported for /proc represents currently free RAM.
     * This is also the basis used by the QNX pidin info FreeMem field.
     */

    if (stat("/proc", &memory_info) == -1)
    {
        perror("stat(/proc)");
        return -1;
    }

    if (memory_info.st_size < 0)
    {
        fprintf(stderr, "Invalid available memory value.\n");
        return -1;
    }

    *available = (uint64_t)memory_info.st_size;

    return 0;
}


/* -----------------------------------------
   CPU INFORMATION
----------------------------------------- */

static void display_cpu_information(void)
{
    struct syspage_entry *system_page;

    struct cpuinfo_entry *cpu_entries;

    unsigned int i;

    system_page = _syspage_ptr;

    cpu_entries = SYSPAGE_ENTRY(cpuinfo);

    printf("\n");
    printf("========================================\n");
    printf("           CPU INFORMATION\n");
    printf("========================================\n");

    printf("Available CPUs : %u\n",
           (unsigned int)system_page->num_cpu);

    for (i = 0; i < system_page->num_cpu; i++)
    {
        printf("\nCPU %u\n", i);

        printf("CPU Type       : %u\n",
               (unsigned int)cpu_entries[i].cpu);

        printf("Speed          : %u MHz\n",
               (unsigned int)cpu_entries[i].speed);

        printf("Hardware ID    : %" PRIu64 "\n",
               (uint64_t)cpu_entries[i].smp_hwcoreid);

        printf("CPU Flags      : 0x%" PRIx64 "\n",
               (uint64_t)cpu_entries[i].flags);
    }
}

/* ==========================================
   CPU UTILIZATION MONITORING
========================================== */

static double display_cpu_utilization(void)
{
    FILE *top_pipe;

    char line[256];

    double user_usage = 0.0;
    double kernel_usage = 0.0;

    double cpu_usage[64] = {0};

    int cpu_found[64] = {0};

    unsigned int cpu;

    double idle;

    double overall_usage = -1.0;

    int found = 0;

    top_pipe = popen("top -b -D 1 -i 2", "r");

    if (top_pipe == NULL)
    {
        printf("\nCPU utilization unavailable.\n");
        return -1.0;
    }

    while (fgets(line, sizeof(line), top_pipe) != NULL)
    {
        char *states = strstr(line, "CPU states:");

        if (states != NULL)
        {
            if (sscanf(states,
                       "CPU states: %lf%% user, %lf%% kernel",
                       &user_usage,
                       &kernel_usage) == 2)
            {
                overall_usage = user_usage + kernel_usage;
                found = 1;
            }
        }

        if (sscanf(line, " CPU %u: %lf%%", &cpu, &idle) == 2)
        {
            if (cpu < 64)
            {
                cpu_usage[cpu] = 100.0 - idle;
                cpu_found[cpu] = 1;
            }
        }
    }

    pclose(top_pipe);

    printf("\n");
    printf("========================================\n");
    printf("          CPU UTILIZATION\n");
    printf("========================================\n");

    if (found)
    {
        printf("Overall CPU Usage : %.2f%%\n",
               overall_usage);
    }
    else
    {
        printf("Overall CPU Usage : Unavailable\n");
    }

    printf("\nIndividual CPU Usage:\n");

    for (cpu = 0; cpu < 64; cpu++)
    {
        if (cpu_found[cpu])
        {
            printf("CPU %u : %.2f%%\n",
                   cpu,
                   cpu_usage[cpu]);
        }
    }

    printf("========================================\n");

    return overall_usage;
}

/* ==========================================
   CPU HEALTH ANALYSIS
========================================== */

static int analyze_cpu_health(double cpu_usage)
{
    printf("\n");
    printf("========================================\n");
    printf("          CPU HEALTH ANALYSIS\n");
    printf("========================================\n");

    if (cpu_usage < 0.0 || cpu_usage > 100.0)
    {
        printf("CPU Status : UNKNOWN\n");
        return -1;
    }

    printf("CPU Utilization : %.2f%%\n", cpu_usage);

    if (cpu_usage >= 95.0)
    {
        printf("CPU Status : SEVERE\n");
        printf("ALERT: Extremely high CPU utilization!\n");
        return 3;
    }
    else if (cpu_usage >= 85.0)
    {
        printf("CPU Status : CRITICAL\n");
        printf("ALERT: High CPU utilization detected!\n");
        return 2;
    }
    else if (cpu_usage >= 70.0)
    {
        printf("CPU Status : WARNING\n");
        printf("WARNING: CPU utilization is elevated.\n");
        return 1;
    }
    else
    {
        printf("CPU Status : HEALTHY\n");
        return 0;
    }
}

/* ==========================================
   PROCESS MONITORING
========================================== */

static void display_process_information(void)
{
    FILE *process_pipe;
    FILE *info_pipe;

    char line[512];
    char command[256];

    unsigned long pid;

    unsigned int total_processes = 0;
    unsigned int total_threads = 0;

    unsigned int displayed = 0;

    process_pipe = popen("pidin ar", "r");

    if (process_pipe == NULL)
    {
        printf("\nProcess information unavailable.\n");
        return;
    }

    printf("\n");
    printf("========================================\n");
    printf("          PROCESS MONITOR\n");
    printf("========================================\n");

    printf("\nPID       PROCESS\n");
    printf("----------------------------------------\n");

    while (fgets(line, sizeof(line), process_pipe) != NULL)
    {
        if (sscanf(line, "%lu %255[^\r\n]", &pid, command) == 2)
        {
            printf("%-9lu %s\n", pid, command);
            displayed++;
        }
    }

    pclose(process_pipe);

    info_pipe = popen("pidin info", "r");

    if (info_pipe != NULL)
    {
        while (fgets(line, sizeof(line), info_pipe) != NULL)
        {
            if (sscanf(line,
                       "Processes: %u, Threads: %u",
                       &total_processes,
                       &total_threads) == 2)
            {
                break;
            }
        }

        pclose(info_pipe);
    }

    printf("\n----------------------------------------\n");

    printf("Total Processes : %u\n", total_processes);

    printf("Total Threads   : %u\n", total_threads);

    printf("Listed Entries  : %u\n", displayed);

    printf("========================================\n");
}

/* ==========================================
   DISK INFORMATION AND HEALTH MONITORING
========================================== */

static int display_disk_information(void)
{
    struct disk_target
    {
        const char *path;
        const char *name;
    };

    static const struct disk_target targets[] =
    {
        {"/",     "ROOT"},
        {"/data", "DATA"},
        {"/boot", "BOOT"},
        {"/usr",  "USR"}
    };

    struct statvfs fs;

    size_t i;


    double total_gb;
    double used_gb;
    double available_gb;
    double usage_percent;
    double used_blocks;

    unsigned long block_size;

    int disk_status = 0;
    int current_status;

    printf("\n");
    printf("========================================\n");
    printf("           DISK INFORMATION\n");
    printf("========================================\n");

    for (i = 0; i < sizeof(targets) / sizeof(targets[0]); i++)
    {
        printf("\nFilesystem : %s\n", targets[i].name);
        printf("Mount Point : %s\n", targets[i].path);

        if (statvfs(targets[i].path, &fs) == -1)
        {
            printf("Disk Status : UNAVAILABLE\n");

            if (disk_status < 1)
                disk_status = 1;

            continue;
        }

        block_size = fs.f_frsize != 0
                   ? fs.f_frsize
                   : fs.f_bsize;

        if (block_size == 0 || fs.f_blocks == 0 ||
            fs.f_bfree > fs.f_blocks ||
            fs.f_bavail > fs.f_blocks)
        {
            printf("Disk Status : INVALID DATA\n");

            if (disk_status < 1)
                disk_status = 1;

            continue;
        }

        used_blocks = (double)(fs.f_blocks - fs.f_bfree);

        total_gb =
            ((double)fs.f_blocks * block_size) /
            (1024.0 * 1024.0 * 1024.0);

        used_gb =
            (used_blocks * block_size) /
            (1024.0 * 1024.0 * 1024.0);

        available_gb =
            ((double)fs.f_bavail * block_size) /
            (1024.0 * 1024.0 * 1024.0);

        usage_percent =
            (used_blocks * 100.0) / fs.f_blocks;

        printf("Total Space : %.2f GB\n", total_gb);
        printf("Used Space  : %.2f GB\n", used_gb);
        printf("Free Space  : %.2f GB\n", available_gb);
        printf("Disk Usage  : %.2f%%\n", usage_percent);

        current_status = 0;

if (fs.f_flag & ST_RDONLY)
{
    printf("Disk Status : READ-ONLY\n");
}
else if (usage_percent >= 90.0)
{
    printf("Disk Status : CRITICAL\n");
    current_status = 2;
}
else if (usage_percent >= 80.0)
{
    printf("Disk Status : WARNING\n");
    current_status = 1;
}
else
{
    printf("Disk Status : HEALTHY\n");
}
        

        if (current_status > disk_status)
            disk_status = current_status;

        printf("----------------------------------------\n");
    }

    printf("========================================\n");

    return disk_status;
}

/* -----------------------------------------
   SYSTEM INFORMATION
----------------------------------------- */

static int display_system_information(void)
{
    struct utsname system_info;

    if (uname(&system_info) == -1)
    {
        perror("uname");
        return -1;
    }

    printf("\n");
    printf("========================================\n");
    printf("          SYSTEM INFORMATION\n");
    printf("========================================\n");

    printf("Operating System : %s\n",
           system_info.sysname);

    printf("Hostname         : %s\n",
           system_info.nodename);

    printf("Release          : %s\n",
           system_info.release);

    printf("Version          : %s\n",
           system_info.version);

    printf("Architecture     : %s\n",
           system_info.machine);

    printf("Process ID       : %ld\n",
           (long)getpid());

    return 0;
}


/* -----------------------------------------
   MEMORY INFORMATION
----------------------------------------- */

static int display_memory_information(void)
{
    uint64_t total_memory;
    uint64_t available_memory;
    uint64_t used_memory;

    double utilization;

    printf("\n");
    printf("========================================\n");
    printf("          MEMORY INFORMATION\n");
    printf("========================================\n");

    total_memory = get_total_memory();

    if (total_memory == 0)
    {
        printf("ERROR: Unable to determine total RAM.\n");
        return -1;
    }

    if (get_available_memory(&available_memory) == -1)
    {
        printf("ERROR: Unable to determine available RAM.\n");
        return -1;
    }

    printf("Total RAM      : %" PRIu64 " bytes\n",
           total_memory);

    printf("Available RAM  : %" PRIu64 " bytes\n",
           available_memory);

    printf("Total RAM      : %" PRIu64 " MB\n",
          (uint64_t)(total_memory / (1024ULL * 1024ULL)));

    printf("Available RAM  : %" PRIu64 " MB\n",
       (uint64_t)(available_memory / (1024ULL * 1024ULL)));

    if (available_memory > total_memory)
    {
        printf("\nWARNING: Available memory exceeds total RAM.\n");
        return -1;
    }

    used_memory = total_memory - available_memory;

    utilization =
        ((double)used_memory / (double)total_memory) * 100.0;

    printf("Used RAM       : %" PRIu64 " MB\n",
       (uint64_t)(used_memory / (1024ULL * 1024ULL)));

 printf("Memory Usage   : %.2f%%\n",
       utilization);

/* MEMORY HEALTH ANALYSIS */

printf("\n========================================\n");
printf("          MEMORY HEALTH ANALYSIS\n");
printf("========================================\n");

printf("Memory Utilization : %.2f%%\n", utilization);

if (utilization >= 95.0)
{
    printf("Memory Status : SEVERE\n");
    return 3;
}
else if (utilization >= 85.0)
{
    printf("Memory Status : CRITICAL\n");
    return 2;
}
else if (utilization >= 70.0)
{
    printf("Memory Status : WARNING\n");
    return 1;
}
else
{
    printf("Memory Status : HEALTHY\n");
    return 0;
}
}


/* -----------------------------------------
   SYSTEM HEALTH
----------------------------------------- */
static void display_system_health(
    int memory_status,
    int cpu_status,
    int disk_status,
    int vehicle_status)
{
    int overall_status = 0;

    printf("\n========================================\n");
    printf("        AUTOSHIELD SYSTEM HEALTH\n");
    printf("========================================\n");

    /* CPU STATUS */
    if (cpu_status == 3)
        printf("CPU Status     : SEVERE\n");
    else if (cpu_status == 2)
        printf("CPU Status     : CRITICAL\n");
    else if (cpu_status == 1)
        printf("CPU Status     : WARNING\n");
    else if (cpu_status == -1)
        printf("CPU Status     : UNKNOWN\n");
    else
        printf("CPU Status     : HEALTHY\n");

    /* MEMORY STATUS */
    if (memory_status == 3)
        printf("Memory Status  : SEVERE\n");
    else if (memory_status == 2)
        printf("Memory Status  : CRITICAL\n");
    else if (memory_status == 1)
        printf("Memory Status  : WARNING\n");
    else if (memory_status == -1)
        printf("Memory Status  : UNKNOWN\n");
    else
        printf("Memory Status  : HEALTHY\n");

    /* DISK STATUS */
    if (disk_status == 2)
        printf("Disk Status    : CRITICAL\n");
    else if (disk_status == 1)
        printf("Disk Status    : WARNING\n");
    else if (disk_status == -1)
        printf("Disk Status    : UNKNOWN\n");
    else
        printf("Disk Status    : HEALTHY\n");

    /* VEHICLE STATUS */
    if (vehicle_status == 2)
        printf("Vehicle Status : CRITICAL\n");
    else if (vehicle_status == 1)
        printf("Vehicle Status : WARNING\n");
    else
        printf("Vehicle Status : HEALTHY\n");

    /* CALCULATE OVERALL SEVERITY */
    if (cpu_status > overall_status)
        overall_status = cpu_status;

    if (memory_status > overall_status)
        overall_status = memory_status;

    if (disk_status > overall_status)
        overall_status = disk_status;

    if (vehicle_status > overall_status)
        overall_status = vehicle_status;

    printf("----------------------------------------\n");

    if (overall_status >= 3)
        printf("Overall Status : SEVERE\n");
    else if (overall_status == 2)
        printf("Overall Status : CRITICAL\n");
    else if (overall_status == 1)
        printf("Overall Status : WARNING\n");
    else if (cpu_status == -1 ||
             memory_status == -1 ||
             disk_status == -1)
        printf("Overall Status : DEGRADED\n");
    else
        printf("Overall Status : HEALTHY\n");

    printf("========================================\n");
}

/* =========================================
   AUTOSHIELD PERSISTENT FAULT LOGGER
========================================= */

static void log_vehicle_fault(
    const char *severity,
    const char *fault_name,
    double value,
    const char *unit)
{
    FILE *log_file;
    time_t current_time;
    struct tm *time_info;
    char timestamp[32];

    log_file = fopen("/home/qnxuser/autoshield_faults.log", "a");

    if (log_file == NULL)
    {
        perror("Unable to open fault log");
        return;
    }

    current_time = time(NULL);
    time_info = localtime(&current_time);

    if (time_info != NULL)
    {
        strftime(
            timestamp,
            sizeof(timestamp),
            "%Y-%m-%d %H:%M:%S",
            time_info
        );
    }
    else
    {
        snprintf(timestamp, sizeof(timestamp), "TIME_UNKNOWN");
    }

    fprintf(
        log_file,
        "[%s] %s | %s | %.2f %s\n",
        timestamp,
        severity,
        fault_name,
        value,
        unit
    );

    fclose(log_file);
}

/* =========================================
   INTELLIGENT FAULT STATE MANAGEMENT
========================================= */
static void update_vehicle_fault(
    int condition,
    int *previous_state,
    int *previous_severity,
    int *initialized,
    const char *fault_name,
    int severity,
    double value,
    const char *unit)
{
    const char *severity_name;

    severity_name = (severity == 2) ? "CRITICAL" : "WARNING";

    /* FIRST OBSERVATION */
    if (!(*initialized))
    {
        *initialized = 1;

        if (condition)
        {
            printf("\n[NEW FAULT] %s\n", fault_name);

            log_vehicle_fault(
                severity_name, fault_name, value, unit
            );
        }

        *previous_state = condition;
        *previous_severity = condition ? severity : 0;
        return;
    }

    /* NEW FAULT */
    if (condition && !(*previous_state))
    {
        printf("\n[NEW FAULT] %s\n", fault_name);

        log_vehicle_fault(
            severity_name, fault_name, value, unit
        );
    }

    /* SEVERITY ESCALATION */
    else if (condition && severity > *previous_severity)
    {
        printf("\n[ESCALATION] %s\n", fault_name);

        log_vehicle_fault(
            severity_name, fault_name, value, unit
        );
    }

    /* RECOVERY */
    else if (!condition && *previous_state)
    {
        printf("\n[RECOVERY] %s\n", fault_name);

        log_vehicle_fault(
            "RECOVERY", fault_name, value, unit
        );
    }

    *previous_state = condition;
    *previous_severity = condition ? severity : 0;
}


/* =========================================
   AUTOSHIELD AUTOMOTIVE TELEMETRY
========================================= */


static int monitor_vehicle_health(void)
{
    static int engine_fault_active = 0;
    static int coolant_fault_active = 0;
    static int battery_fault_active = 0;
    static int oil_fault_active = 0;

    static int engine_initialized = 0;
    static int coolant_initialized = 0;
    static int battery_initialized = 0;
    static int oil_initialized = 0;

    static int engine_severity = 0;
    static int coolant_severity = 0;
    static int battery_severity = 0;
    static int oil_severity = 0;

    VehicleTelemetry telemetry;
    int previous_telemetry_state = load_telemetry_state();

    double engine_temp;
    double coolant_temp;
    double battery_voltage;
    double oil_pressure;
    double vehicle_speed;

    int vehicle_status = 0;
    int active_faults;

    int engine_severity_current = 0;
    int coolant_severity_current = 0;
    int battery_severity_current = 0;
    int oil_severity_current = 0;

    printf("\n========================================\n");
    printf("       RECEIVING VEHICLE TELEMETRY\n");
    printf("========================================\n");

    if (vehicle_telemetry_receive(&telemetry) != 0)
    {
        printf("\n[CRITICAL] VEHICLE TELEMETRY UNAVAILABLE\n");
        printf("[ALERT] No valid telemetry received.\n");

        if (previous_telemetry_state != 0)
        {
            log_telemetry_event("TELEMETRY_LOST");
        }

        save_telemetry_state(0);

        return 2;
    }

    if (previous_telemetry_state == 0)
    {
        log_telemetry_event("TELEMETRY_RESTORED");
    }

    save_telemetry_state(1);

    engine_temp = telemetry.engine_temp;
    coolant_temp = telemetry.coolant_temp;
    battery_voltage = telemetry.battery_voltage;
    oil_pressure = telemetry.oil_pressure;
    vehicle_speed = telemetry.vehicle_speed;

    printf("\nTelemetry Sequence : %lu\n", telemetry.sequence);
    printf("Engine Temperature : %.1f C\n", engine_temp);
    printf("Coolant Temperature: %.1f C\n", coolant_temp);
    printf("Battery Voltage    : %.2f V\n", battery_voltage);
    printf("Oil Pressure       : %.1f PSI\n", oil_pressure);
    printf("Vehicle Speed      : %.1f km/h\n", vehicle_speed);

    printf("\n========================================\n");
    printf("       VEHICLE FAULT DETECTION\n");
    printf("========================================\n");

    /* ENGINE TEMPERATURE */

    if (engine_temp >= 115.0)
        engine_severity_current = 2;
    else if (engine_temp >= 105.0)
        engine_severity_current = 1;

    update_vehicle_fault(
        engine_severity_current > 0,
        &engine_fault_active,
        &engine_severity,
        &engine_initialized,
        "ENGINE_OVERHEATING",
        engine_severity_current,
        engine_temp,
        "C"
    );

    if (engine_severity_current > vehicle_status)
        vehicle_status = engine_severity_current;

    /* COOLANT TEMPERATURE */

    if (coolant_temp >= 115.0)
        coolant_severity_current = 2;
    else if (coolant_temp >= 105.0)
        coolant_severity_current = 1;

    update_vehicle_fault(
        coolant_severity_current > 0,
        &coolant_fault_active,
        &coolant_severity,
        &coolant_initialized,
        "COOLANT_OVERHEATING",
        coolant_severity_current,
        coolant_temp,
        "C"
    );

    if (coolant_severity_current > vehicle_status)
        vehicle_status = coolant_severity_current;

    /* BATTERY VOLTAGE */

    if (battery_voltage < 11.2)
        battery_severity_current = 2;
    else if (battery_voltage < 11.8)
        battery_severity_current = 1;

    update_vehicle_fault(
        battery_severity_current > 0,
        &battery_fault_active,
        &battery_severity,
        &battery_initialized,
        "LOW_BATTERY_VOLTAGE",
        battery_severity_current,
        battery_voltage,
        "V"
    );

    if (battery_severity_current > vehicle_status)
        vehicle_status = battery_severity_current;

    /* OIL PRESSURE */

    if (oil_pressure < 15.0)
        oil_severity_current = 2;
    else if (oil_pressure < 20.0)
        oil_severity_current = 1;

    update_vehicle_fault(
        oil_severity_current > 0,
        &oil_fault_active,
        &oil_severity,
        &oil_initialized,
        "LOW_OIL_PRESSURE",
        oil_severity_current,
        oil_pressure,
        "PSI"
    );

    if (oil_severity_current > vehicle_status)
        vehicle_status = oil_severity_current;

    active_faults =
        engine_fault_active +
        coolant_fault_active +
        battery_fault_active +
        oil_fault_active;

    printf("\nActive Vehicle Faults : %d\n", active_faults);

    printf("----------------------------------------\n");

    if (vehicle_status == 2)
        printf("VEHICLE HEALTH: CRITICAL\n");
    else if (vehicle_status == 1)
        printf("VEHICLE HEALTH: WARNING\n");
    else
        printf("VEHICLE HEALTH: HEALTHY\n");

    printf("========================================\n");

    return vehicle_status;
}

/* =========================================
   AUTOSHIELD HEALTH SNAPSHOT
========================================= */

static void save_health_snapshot(
    int cpu_status,
    int memory_status,
    int disk_status,
    int vehicle_status)
{
    FILE *file;

    file = fopen("/home/qnxuser/autoshield_health.txt", "w");

    if (file == NULL)
    {
        perror("Unable to save health snapshot");
        return;
    }

    fprintf(file, "%d %d %d %d\n",
            cpu_status,
            memory_status,
            disk_status,
            vehicle_status);

    fclose(file);
}
/* -----------------------------------------
   MAIN MONITORING FUNCTION
----------------------------------------- */
int system_monitor_run(void)
{
    int memory_status;
    int cpu_status;
    int disk_status;
    int vehicle_status = 0;
    double cpu_usage;

    printf("\n");
    printf("================================================\n");
    printf("             AUTOSHIELD v1.0\n");
    printf("          QNX SYSTEM MONITOR\n");
    printf("================================================\n");

    if (_syspage_ptr == NULL)
    {
        fprintf(stderr, "ERROR: System page unavailable.\n");
        return EXIT_FAILURE;
    }

    if (display_system_information() == -1)
    {
        return EXIT_FAILURE;
    }

display_cpu_information();

/* CPU UTILIZATION */
cpu_usage = display_cpu_utilization();

/* CPU HEALTH ANALYSIS */
cpu_status = analyze_cpu_health(cpu_usage);

/* PROCESS INFORMATION */
display_process_information();

/* DISK INFORMATION */
disk_status = display_disk_information();

/* MEMORY INFORMATION */
memory_status = display_memory_information();
/* AUTOMOTIVE TELEMETRY */
vehicle_status = monitor_vehicle_health();
/* SYSTEM HEALTH */
display_system_health(
    memory_status,
    cpu_status,
    disk_status,
    vehicle_status
);
save_health_snapshot(
    cpu_status,
    memory_status,
    disk_status,
    vehicle_status
);
    printf("\n");
    printf("================================================\n");
    printf("        AUTOSHIELD MONITOR COMPLETED\n");
    printf("================================================\n");

    /*
     * A warning/critical health state is a monitoring result, not an
     * execution failure. Return success when the monitoring pass completed.
     * The component health levels are reported by display_system_health().
     */
    return EXIT_SUCCESS;
}