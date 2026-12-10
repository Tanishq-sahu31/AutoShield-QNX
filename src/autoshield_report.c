#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HEALTH_FILE "/home/qnxuser/autoshield_health.txt"
#define RECOVERY_FILE "/home/qnxuser/autoshield_recovery.log"

#define LINE_SIZE 512

const char *health_name(int status)
{
    switch (status)
    {
        case 0: return "HEALTHY";
        case 1: return "WARNING";
        case 2: return "CRITICAL";
        case 3: return "SEVERE";
        default: return "UNKNOWN";
    }
}

int main(void)
{
    FILE *file;
    char line[LINE_SIZE];

    int cpu, memory, disk, vehicle;
    int overall = 0;

    int launches = 0;
    int terminations = 0;
    int restarts = 0;
    int timeouts = 0;
    int shutdowns = 0;
    int restart_limits = 0;

    printf("\n");
    printf("================================================\n");
    printf("          AUTOSHIELD UNIFIED HEALTH REPORT\n");
    printf("================================================\n");

    /* READ LATEST SYSTEM HEALTH */

    file = fopen(HEALTH_FILE, "r");

    if (file == NULL)
    {
        printf("\nHealth snapshot unavailable.\n");
        printf("Run AutoShield Monitor first.\n");
        return EXIT_FAILURE;
    }

    if (fscanf(file, "%d %d %d %d",
               &cpu, &memory, &disk, &vehicle) != 4)
    {
        fclose(file);
        printf("Invalid health snapshot.\n");
        return EXIT_FAILURE;
    }

    fclose(file);

    /* CALCULATE OVERALL HEALTH */

    if (cpu > overall) overall = cpu;
    if (memory > overall) overall = memory;
    if (disk > overall) overall = disk;
    if (vehicle > overall) overall = vehicle;

    /* READ RECOVERY EVENTS */

    file = fopen(RECOVERY_FILE, "r");

    if (file != NULL)
    {
        while (fgets(line, sizeof(line), file) != NULL)
        {
            if (strstr(line, "MONITOR_STARTED") != NULL)
                launches++;

            if (strstr(line, "MONITOR_PROCESS_TERMINATED") != NULL)
                terminations++;

            if (strstr(line, "MONITOR_RESTART_INITIATED") != NULL)
                restarts++;

            if (strstr(line, "MONITOR_HEARTBEAT_TIMEOUT") != NULL)
                timeouts++;

            if (strstr(line, "SUPERVISOR_SHUTDOWN") != NULL)
                shutdowns++;

            if (strstr(line, "MAX_RESTART_LIMIT_REACHED") != NULL)
                restart_limits++;
        }

        fclose(file);
    }

    /* DISPLAY SYSTEM HEALTH */

    printf("\n");
    printf("-----------------------------------------------\n");
    printf("             SYSTEM HEALTH\n");
    printf("-----------------------------------------------\n");

    printf("CPU Health       : %s\n", health_name(cpu));
    printf("Memory Health    : %s\n", health_name(memory));
    printf("Disk Health      : %s\n", health_name(disk));
    printf("Vehicle Health   : %s\n", health_name(vehicle));

    printf("-----------------------------------------------\n");

    if (overall == 3)
        printf("OVERALL STATUS   : SEVERE\n");
    else if (overall == 2)
        printf("OVERALL STATUS   : CRITICAL\n");
    else if (overall == 1)
        printf("OVERALL STATUS   : WARNING\n");
    else
        printf("OVERALL STATUS   : HEALTHY\n");

    /* DISPLAY RECOVERY ANALYTICS */

    printf("\n");
    printf("-----------------------------------------------\n");
    printf("            RECOVERY ANALYTICS\n");
    printf("-----------------------------------------------\n");

    printf("Monitor Launches       : %d\n", launches);
    printf("Process Terminations   : %d\n", terminations);
    printf("Restart Attempts       : %d\n", restarts);
    printf("Heartbeat Timeouts     : %d\n", timeouts);
    printf("Restart Limit Events   : %d\n", restart_limits);
    printf("Supervisor Shutdowns   : %d\n", shutdowns);

    printf("\n");
    printf("================================================\n");
    printf("       AUTOSHIELD REPORT GENERATED\n");
    printf("================================================\n");

    return EXIT_SUCCESS;
}
