#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/select.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>

#define WORKER_PATH "/home/qnxuser/autoshield_worker"
#define LOG_PATH "/home/qnxuser/autoshield_recovery.log"

#define MAX_RESTARTS 3
#define HEARTBEAT_TIMEOUT 4
#define REQUIRED_HEALTHY_SECONDS 5

static void log_event(const char *message, pid_t pid)
{
    FILE *file = fopen(LOG_PATH, "a");

    if (file == NULL)
    {
        perror("Recovery log");
        return;
    }

    fprintf(file, "[%ld] %s | PID: %d\n",
            (long)time(NULL), message, (int)pid);

    fclose(file);
}

static pid_t start_worker(int attempt, int *read_fd)
{
    int pipe_fd[2];
    pid_t pid;
    char attempt_text[16];
    char fd_text[16];

    if (pipe(pipe_fd) < 0)
    {
        perror("pipe failed");
        return -1;
    }

    pid = fork();

    if (pid < 0)
    {
        perror("fork failed");
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        return -1;
    }

    if (pid == 0)
    {
        close(pipe_fd[0]);

        snprintf(attempt_text, sizeof(attempt_text), "%d", attempt);
        snprintf(fd_text, sizeof(fd_text), "%d", pipe_fd[1]);

        execl(WORKER_PATH,
              "autoshield_worker",
              attempt_text,
              fd_text,
              (char *)NULL);

        perror("Worker execution failed");
        _exit(127);
    }

    close(pipe_fd[1]);

    *read_fd = pipe_fd[0];

    if (fcntl(*read_fd, F_SETFL, O_NONBLOCK) < 0)
    {
        perror("fcntl failed");
        kill(pid, SIGTERM);
        waitpid(pid, NULL, 0);
        close(*read_fd);
        return -1;
    }

    printf("\n[MANAGER] Worker started. PID: %d\n", (int)pid);

    log_event("WORKER_STARTED", pid);

    return pid;
}

int main(void)
{
    pid_t worker_pid;
    pid_t result;

    int read_fd;
    int status;
    int restart_count = 0;
    int healthy_seconds = 0;

    int heartbeat_received;
    int recovery_success = 0;

    time_t last_heartbeat;
    time_t recovery_start;

    char buffer[128];
    ssize_t bytes_read;

    printf("\n");
    printf("============================================\n");
    printf("     AUTOSHIELD RECOVERY MANAGER v3.0\n");
    printf("          IPC HEARTBEAT MONITOR\n");
    printf("============================================\n");

    worker_pid = start_worker(1, &read_fd);

    if (worker_pid < 0)
        return EXIT_FAILURE;

    last_heartbeat = time(NULL);
    recovery_start = 0;

    while (1)
    {
        heartbeat_received = 0;

        bytes_read = read(read_fd, buffer, sizeof(buffer));

        if (bytes_read > 0)
        {
            heartbeat_received = 1;
            last_heartbeat = time(NULL);

            printf("[IPC] Received %ld heartbeat byte(s).\n",
                   (long)bytes_read);
        }

        result = waitpid(worker_pid, &status, WNOHANG);

        if (result < 0)
        {
            perror("waitpid failed");
            close(read_fd);
            return EXIT_FAILURE;
        }

        if (result > 0)
        {
            printf("\n[FAULT] Worker process terminated.\n");

            log_event("WORKER_TERMINATED", worker_pid);

            close(read_fd);
            goto restart_worker;
        }

        if (time(NULL) - last_heartbeat >= HEARTBEAT_TIMEOUT)
        {
            printf("\n[FAULT] HEARTBEAT TIMEOUT!\n");
            printf("[FAULT] Worker is alive but unresponsive.\n");

            log_event("HEARTBEAT_TIMEOUT_DETECTED", worker_pid);

            printf("[RECOVERY] Terminating unresponsive worker.\n");

            kill(worker_pid, SIGTERM);
            waitpid(worker_pid, &status, 0);

            log_event("UNRESPONSIVE_WORKER_TERMINATED", worker_pid);

            close(read_fd);

            goto restart_worker;
        }

        if (restart_count > 0 && heartbeat_received)
        {
            healthy_seconds++;

            printf("[HEALTH CHECK] Communication healthy: %d/%d\n",
                   healthy_seconds,
                   REQUIRED_HEALTHY_SECONDS);

            if (healthy_seconds >= REQUIRED_HEALTHY_SECONDS)
            {
                recovery_success = 1;
                break;
            }
        }

        sleep(1);
        continue;

restart_worker:

        if (restart_count >= MAX_RESTARTS)
        {
            printf("\n[RECOVERY FAILED] Restart limit reached.\n");
            log_event("MAX_RESTART_LIMIT_REACHED", worker_pid);
            break;
        }

        restart_count++;

        printf("\n[RECOVERY] Restart attempt %d/%d\n",
               restart_count, MAX_RESTARTS);

        log_event("WORKER_RESTART_INITIATED", worker_pid);

        sleep(2);

        healthy_seconds = 0;

        worker_pid = start_worker(restart_count + 1, &read_fd);

        if (worker_pid < 0)
        {
            printf("[RECOVERY FAILED] Worker launch failed.\n");
            return EXIT_FAILURE;
        }

        last_heartbeat = time(NULL);
        recovery_start = time(NULL);

        (void)recovery_start;
    }

    if (recovery_success)
    {
        printf("\n============================================\n");
        printf("          RECOVERY SUCCESSFUL!\n");
        printf("============================================\n");

        log_event("IPC_RECOVERY_VERIFIED", worker_pid);

        printf("[MANAGER] Stopping test worker.\n");

        kill(worker_pid, SIGTERM);
        waitpid(worker_pid, &status, 0);

        log_event("WORKER_STOPPED_AFTER_VERIFICATION", worker_pid);
    }

    close(read_fd);

    printf("\n[MANAGER] Recovery Manager shutting down.\n");

    return recovery_success ? EXIT_SUCCESS : EXIT_FAILURE;
}