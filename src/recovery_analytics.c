#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOG_FILE "/home/qnxuser/autoshield_recovery.log"
#define LINE_SIZE 512

int main(void)
{
    FILE *file;
    char line[LINE_SIZE];

    int monitor_started = 0;
    int monitor_terminated = 0;
    int restart_initiated = 0;
    int heartbeat_timeouts = 0;
    int max_restart_events = 0;
    int supervisor_shutdowns = 0;

    printf("\n");
    printf("============================================\n");
    printf("       AUTOSHIELD RECOVERY ANALYTICS\n");
    printf("============================================\n");

    file = fopen(LOG_FILE, "r");

    if (file == NULL)
    {
        perror("Unable to open recovery log");
        return EXIT_FAILURE;
    }

    while (fgets(line, sizeof(line), file) != NULL)
    {
        if (strstr(line, "MONITOR_STARTED") != NULL)
            monitor_started++;

        if (strstr(line, "MONITOR_PROCESS_TERMINATED") != NULL)
            monitor_terminated++;

        if (strstr(line, "MONITOR_RESTART_INITIATED") != NULL)
            restart_initiated++;

        if (strstr(line, "MONITOR_HEARTBEAT_TIMEOUT") != NULL)
            heartbeat_timeouts++;

        if (strstr(line, "MAX_RESTART_LIMIT_REACHED") != NULL)
            max_restart_events++;

        if (strstr(line, "SUPERVISOR_SHUTDOWN") != NULL)
            supervisor_shutdowns++;
    }

    fclose(file);

    printf("\n");
    printf("============================================\n");
    printf("          RECOVERY STATISTICS\n");
    printf("============================================\n");

    printf("Monitor Launches       : %d\n", monitor_started);
    printf("Monitor Terminations   : %d\n", monitor_terminated);
    printf("Restart Attempts       : %d\n", restart_initiated);
    printf("Heartbeat Timeouts     : %d\n", heartbeat_timeouts);
    printf("Restart Limit Events   : %d\n", max_restart_events);
    printf("Supervisor Shutdowns  : %d\n", supervisor_shutdowns);

    printf("--------------------------------------------\n");

    printf("Recorded Restart Events: %d\n", restart_initiated);

    printf("============================================\n");
    printf("       ANALYTICS COMPLETED\n");
    printf("============================================\n");

    return EXIT_SUCCESS;
}