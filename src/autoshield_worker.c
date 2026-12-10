#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

int main(int argc, char *argv[])
{
    int attempt;
    int pipe_fd;
    int heartbeat = 0;

    if (argc < 3)
    {
        fprintf(stderr, "Usage: worker <attempt> <pipe_fd>\n");
        return EXIT_FAILURE;
    }

    attempt = atoi(argv[1]);
    pipe_fd = atoi(argv[2]);

    printf("\n[AUTOSHIELD WORKER] Started\n");
    printf("[WORKER] PID: %d\n", getpid());
    printf("[WORKER] Attempt: %d\n", attempt);

    if (attempt == 1)
    {
        printf("[WORKER] Sending initial heartbeats...\n");

        while (heartbeat < 3)
        {
            heartbeat++;

            if (write(pipe_fd, "H", 1) != 1)
            {
                perror("[WORKER] Heartbeat write failed");
                close(pipe_fd);
                return EXIT_FAILURE;
            }

            printf("[WORKER] Heartbeat sent: %d\n", heartbeat);
            sleep(1);
        }

        printf("\n[WORKER] Simulating unresponsive process!\n");

        /* Process remains alive but stops communicating. */
        while (1)
            sleep(1);
    }

    printf("[WORKER] Entering healthy mode.\n");

    while (1)
    {
        heartbeat++;

        if (write(pipe_fd, "H", 1) != 1)
        {
            perror("[WORKER] Heartbeat write failed");
            close(pipe_fd);
            return EXIT_FAILURE;
        }

        printf("[WORKER] Heartbeat sent: %d\n", heartbeat);

        sleep(1);
    }

    close(pipe_fd);
    return EXIT_SUCCESS;
}