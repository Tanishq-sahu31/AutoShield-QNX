#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>

#include "system_monitor.h"

static volatile sig_atomic_t keep_running = 1;

static void handle_shutdown(int signal_number)
{
    (void)signal_number;
    keep_running = 0;
}

int main(int argc, char *argv[])
{
    int heartbeat_fd = -1;

    if (argc > 1)
        heartbeat_fd = atoi(argv[1]);

    if (signal(SIGINT, handle_shutdown) == SIG_ERR)
    {
        perror("SIGINT handler");
        return EXIT_FAILURE;
    }

    printf("\n");
    printf("========================================\n");
    printf("       AUTOSHIELD SYSTEM MONITOR\n");
    printf("       SUPERVISED MODE\n");
    printf("========================================\n");

    printf("Monitoring started.\n");
    printf("Press CTRL+C to stop.\n");

    while (keep_running)
    {
        if (system_monitor_run() != EXIT_SUCCESS)
        {
            fprintf(stderr,
                    "\n[MONITOR] Execution error detected.\n");
        }

        /*
         * Send heartbeat only after completing
         * a monitoring pass.
         */
        if (heartbeat_fd >= 0 && keep_running)
        {
            char heartbeat = 'H';

            if (write(heartbeat_fd, &heartbeat, 1) != 1)
            {
                perror("[MONITOR] Heartbeat transmission failed");
                close(heartbeat_fd);
                heartbeat_fd = -1;
            }
            else
            {
                printf("\n[MONITOR] Supervisor heartbeat sent.\n");
            }
        }

        if (keep_running)
            sleep(2);
    }

    if (heartbeat_fd >= 0)
        close(heartbeat_fd);

    printf("\n[AUTOSHIELD] Monitoring stopped.\n");

    return EXIT_SUCCESS;
}