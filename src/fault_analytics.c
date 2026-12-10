#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define LOG_FILE "/home/qnxuser/autoshield_faults.log"
#define MAX_FAULTS 100
#define LINE_SIZE 512

typedef struct
{
    char name[100];
    int active;
    int warnings;
    int criticals;
    int recoveries;
} FaultRecord;

static FaultRecord faults[MAX_FAULTS];
static int fault_count = 0;

static int total_events = 0;
static int warning_events = 0;
static int critical_events = 0;
static int recovery_events = 0;

static char latest_critical[LINE_SIZE] = "None";

/* Normalize historical fault names */
static const char *normalize_fault_name(const char *name)
{
    if (strcmp(name, "HIGH_ENGINE_TEMPERATURE") == 0 ||
        strcmp(name, "ENGINE_OVERHEATING") == 0)
        return "ENGINE_OVERHEATING";

    if (strcmp(name, "HIGH_COOLANT_TEMPERATURE") == 0 ||
        strcmp(name, "COOLANT_OVERHEATING") == 0)
        return "COOLANT_OVERHEATING";

    if (strcmp(name, "BATTERY_VOLTAGE_LOW") == 0 ||
        strcmp(name, "LOW_BATTERY_VOLTAGE") == 0)
        return "LOW_BATTERY_VOLTAGE";

    return name;
}

static void trim(char *text)
{
    int length = (int)strlen(text);

    while (length > 0 &&
           isspace((unsigned char)text[length - 1]))
    {
        text[--length] = '\0';
    }

    while (*text && isspace((unsigned char)*text))
    {
        memmove(text, text + 1, strlen(text));
    }
}

static int find_fault(const char *name)
{
    int i;

    for (i = 0; i < fault_count; i++)
    {
        if (strcmp(faults[i].name, name) == 0)
            return i;
    }

    if (fault_count >= MAX_FAULTS)
        return -1;

    strncpy(faults[fault_count].name,
            name,
            sizeof(faults[fault_count].name) - 1);

    faults[fault_count].name[
        sizeof(faults[fault_count].name) - 1
    ] = '\0';

    faults[fault_count].active = 0;
    faults[fault_count].warnings = 0;
    faults[fault_count].criticals = 0;
    faults[fault_count].recoveries = 0;

    return fault_count++;
}

static int analyze_log(void)
{
    FILE *file;
    char line[LINE_SIZE];

    char timestamp[40];
    char severity[20];
    char fault_name[100];
    char unit[20];

    const char *normalized_name;

    double value;
    int index;

    file = fopen(LOG_FILE, "r");

    if (file == NULL)
    {
        perror("Unable to open fault log");
        return -1;
    }

    while (fgets(line, sizeof(line), file) != NULL)
    {
        if (sscanf(line,
                   "[%39[^]]] %19[^|]| %99[^|]| %lf %19s",
                   timestamp,
                   severity,
                   fault_name,
                   &value,
                   unit) != 5)
        {
            continue;
        }

        trim(severity);
        trim(fault_name);

        normalized_name = normalize_fault_name(fault_name);

        index = find_fault(normalized_name);

        if (index == -1)
            continue;

        total_events++;

        if (strcmp(severity, "WARNING") == 0)
        {
            warning_events++;
            faults[index].warnings++;
            faults[index].active = 1;
        }
        else if (strcmp(severity, "CRITICAL") == 0)
        {
            critical_events++;
            faults[index].criticals++;
            faults[index].active = 1;

            snprintf(latest_critical,
                     sizeof(latest_critical),
                     "%s", line);
        }
        else if (strcmp(severity, "RECOVERY") == 0)
        {
            recovery_events++;
            faults[index].recoveries++;
            faults[index].active = 0;
        }
    }

    fclose(file);

    return 0;
}

int main(void)
{
    int i;
    int active_faults = 0;

    printf("\n");
    printf("============================================\n");
    printf("       AUTOSHIELD FAULT ANALYTICS v2.0\n");
    printf("============================================\n");

    if (analyze_log() != 0)
        return EXIT_FAILURE;

    printf("\n");
    printf("----------- EVENT SUMMARY -----------------\n");

    printf("Total Events       : %d\n", total_events);
    printf("Warning Events     : %d\n", warning_events);
    printf("Critical Events    : %d\n", critical_events);
    printf("Recovery Events    : %d\n", recovery_events);

    printf("\n");
    printf("----------- CONSOLIDATED FAULT HISTORY -----\n");

    for (i = 0; i < fault_count; i++)
    {
        printf("\nFault Name     : %s\n", faults[i].name);
        printf("Warnings       : %d\n", faults[i].warnings);
        printf("Criticals      : %d\n", faults[i].criticals);
        printf("Recoveries     : %d\n", faults[i].recoveries);

        printf("Current State  : %s\n",
               faults[i].active ? "ACTIVE" : "RECOVERED");

        if (faults[i].active)
            active_faults++;
    }

    printf("\n");
    printf("----------- CURRENT HEALTH ----------------\n");

    printf("Active Faults : %d\n", active_faults);

    if (active_faults > 0)
        printf("Status        : FAULTS DETECTED\n");
    else
        printf("Status        : NO ACTIVE FAULTS\n");

    printf("\n");
    printf("----------- LATEST CRITICAL EVENT ----------\n");

    printf("%s\n", latest_critical);

    printf("\n============================================\n");
    printf("       ANALYTICS COMPLETED\n");
    printf("============================================\n");

    return EXIT_SUCCESS;
}