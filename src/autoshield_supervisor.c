#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>

#define MONITOR_PATH "/home/qnxuser/autoshield_monitor"
#define LOG_PATH "/home/qnxuser/autoshield_recovery.log"

#define MAX_RESTARTS 3
#define HEARTBEAT_TIMEOUT 15
#define STARTUP_TIMEOUT 30

static volatile sig_atomic_t running = 1;

static void handle_shutdown(int sig)
{
    (void)sig;
    running = 0;
}

static void log_event(const char *event, pid_t pid)
{
    FILE *file = fopen(LOG_PATH, "a");

    if (file == NULL)
        return;

    fprintf(file, "[%ld] %s | PID: %d\n",
            (long)time(NULL), event, (int)pid);

    fclose(file);
}

static pid_t launch_monitor(int *read_fd)
{
    int pipe_fd[2];
    pid_t pid;
    char fd_text[16];

    if (pipe(pipe_fd) == -1)
    {
        perror("pipe");
        return -1;
    }

    pid = fork();

    if (pid < 0)
    {
        perror("fork");
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        return -1;
    }

    if (pid == 0)
    {
        close(pipe_fd[0]);

        snprintf(fd_text, sizeof(fd_text), "%d", pipe_fd[1]);

        execl(MONITOR_PATH,
              "autoshield_monitor",
              fd_text,
              (char *)NULL);

        perror("Monitor execution failed");
        _exit(127);
    }

    close(pipe_fd[1]);

    if (fcntl(pipe_fd[0], F_SETFL, O_NONBLOCK) == -1)
    {
        perror("fcntl");

        kill(pid, SIGTERM);
        waitpid(pid, NULL, 0);
        close(pipe_fd[0]);

        return -1;
    }

    *read_fd = pipe_fd[0];

    printf("\n[SUPERVISOR] Monitor launched. PID: %d\n",
           (int)pid);

    log_event("MONITOR_STARTED", pid);

    return pid;
}

int main(void)
{
    pid_t monitor_pid;
    pid_t result;

    int read_fd;
    int status;
    int restart_count = 0;

    char buffer[128];
    ssize_t bytes;

    time_t last_heartbeat;
    time_t startup_time;

    signal(SIGINT, handle_shutdown);
    signal(SIGTERM, handle_shutdown);

    printf("\n");
    printf("============================================\n");
    printf("       AUTOSHIELD SYSTEM SUPERVISOR\n");
    printf("============================================\n");

    monitor_pid = launch_monitor(&read_fd);

    if (monitor_pid < 0)
        return EXIT_FAILURE;

    startup_time = time(NULL);
    last_heartbeat = startup_time;

    while (running)
    {
        bytes = read(read_fd, buffer, sizeof(buffer));

        if (bytes > 0)
        {
            last_heartbeat = time(NULL);

            printf("[SUPERVISOR] Received %ld heartbeat(s).\n",
                   (long)bytes);
        }

        result = waitpid(monitor_pid, &status, WNOHANG);

        if (result < 0)
        {
            perror("waitpid");
            break;
        }

        if (result > 0)
        {
            printf("\n[SUPERVISOR] Monitor process terminated.\n");

            log_event("MONITOR_PROCESS_TERMINATED", monitor_pid);

            close(read_fd);

            goto recover;
        }

        if (time(NULL) - last_heartbeat >=
            ((time(NULL) - startup_time < STARTUP_TIMEOUT)
             ? STARTUP_TIMEOUT : HEARTBEAT_TIMEOUT))
        {
            printf("\n[SUPERVISOR] HEARTBEAT TIMEOUT!\n");
            printf("[SUPERVISOR] Monitor is unresponsive.\n");

            log_event("MONITOR_HEARTBEAT_TIMEOUT", monitor_pid);

            kill(monitor_pid, SIGTERM);
            waitpid(monitor_pid, &status, 0);

            close(read_fd);

            goto recover;
        }

        sleep(1);
        continue;

recover:

        if (!running)
            break;

        if (restart_count >= MAX_RESTARTS)
        {
            printf("\n[SUPERVISOR] Maximum restart limit reached.\n");

            log_event("MAX_RESTART_LIMIT_REACHED", monitor_pid);
            break;
        }

        restart_count++;

        printf("\n[SUPERVISOR] Restarting monitor: %d/%d\n",
               restart_count, MAX_RESTARTS);

        log_event("MONITOR_RESTART_INITIATED", monitor_pid);

        sleep(2);

        monitor_pid = launch_monitor(&read_fd);

        if (monitor_pid < 0)
        {
            printf("[SUPERVISOR] Restart failed.\n");
            break;
        }

        startup_time = time(NULL);
        last_heartbeat = startup_time;
    }

    printf("\n[SUPERVISOR] Shutting down.\n");

    /*
     * Clean up only our own monitor process.
     */
    kill(monitor_pid, SIGTERM);
    waitpid(monitor_pid, &status, 0);

    close(read_fd);

    log_event("SUPERVISOR_SHUTDOWN", monitor_pid);

    return EXIT_SUCCESS;
}