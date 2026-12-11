#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "vehicle_telemetry.h"

static void generate_telemetry(
    VehicleTelemetry *data,
    int scenario,
    unsigned long sequence)
{
    data->sequence = sequence;

    switch (scenario)
    {
        /* NORMAL */
        case 0:
            data->engine_temp = 90.0;
            data->coolant_temp = 88.0;
            data->battery_voltage = 12.6;
            data->oil_pressure = 35.0;
            data->vehicle_speed = 60.0;
            break;

        /* ENGINE AND COOLANT WARNING */
        case 1:
            data->engine_temp = 110.0;
            data->coolant_temp = 108.0;
            data->battery_voltage = 12.4;
            data->oil_pressure = 32.0;
            data->vehicle_speed = 75.0;
            break;

        /* BATTERY AND OIL WARNING */
        case 2:
            data->engine_temp = 92.0;
            data->coolant_temp = 90.0;
            data->battery_voltage = 11.5;
            data->oil_pressure = 18.0;
            data->vehicle_speed = 45.0;
            break;

        /* CRITICAL */
        case 3:
            data->engine_temp = 120.0;
            data->coolant_temp = 115.0;
            data->battery_voltage = 10.9;
            data->oil_pressure = 12.0;
            data->vehicle_speed = 80.0;
            break;

        default:
            data->engine_temp = 90.0;
            data->coolant_temp = 88.0;
            data->battery_voltage = 12.6;
            data->oil_pressure = 35.0;
            data->vehicle_speed = 60.0;
            break;
    }
}

int main(int argc, char *argv[])
{
    int sock;
    int scenario = 0;
    int fixed_scenario = -1;

    unsigned long sequence = 1;

    struct sockaddr_in destination;

    VehicleTelemetry telemetry;

    char message[VEHICLE_BUFFER_SIZE];

    if (argc > 1)
    {
        if (strcmp(argv[1], "normal") == 0)
            fixed_scenario = 0;

        else if (strcmp(argv[1], "warning") == 0)
            fixed_scenario = 1;

        else if (strcmp(argv[1], "battery") == 0)
            fixed_scenario = 2;

        else if (strcmp(argv[1], "critical") == 0)
            fixed_scenario = 3;

        else if (strcmp(argv[1], "cycle") == 0)
            fixed_scenario = -1;

        else
        {
            printf("Usage: %s [normal|warning|battery|critical|cycle]\n",
                   argv[0]);

            return EXIT_FAILURE;
        }
    }

    sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == -1)
    {
        perror("Unable to create UDP socket");
        return EXIT_FAILURE;
    }

    memset(&destination, 0, sizeof(destination));

    destination.sin_family = AF_INET;
    destination.sin_port = htons(VEHICLE_UDP_PORT);

    if (inet_pton(AF_INET, "127.0.0.1",
                  &destination.sin_addr) != 1)
    {
        fprintf(stderr, "Invalid destination address.\n");
        close(sock);
        return EXIT_FAILURE;
    }

    printf("\n");
    printf("========================================\n");
    printf("      AUTOSHIELD VEHICLE SIMULATOR\n");
    printf("========================================\n");

    printf("UDP destination : 127.0.0.1\n");
    printf("UDP port        : %d\n", VEHICLE_UDP_PORT);
    printf("Mode            : %s\n",
           argc > 1 ? argv[1] : "cycle");

    printf("========================================\n\n");

    while (1)
    {
        int selected_scenario;

        if (fixed_scenario == -1)
        {
            selected_scenario = scenario;
            scenario = (scenario + 1) % 4;
        }
        else
        {
            selected_scenario = fixed_scenario;
        }

        generate_telemetry(
            &telemetry,
            selected_scenario,
            sequence
        );

        snprintf(
            message,
            sizeof(message),
            "%lu,%.1f,%.1f,%.2f,%.1f,%.1f",
            telemetry.sequence,
            telemetry.engine_temp,
            telemetry.coolant_temp,
            telemetry.battery_voltage,
            telemetry.oil_pressure,
            telemetry.vehicle_speed
        );

        if (sendto(
                sock,
                message,
                strlen(message),
                0,
                (struct sockaddr *)&destination,
                sizeof(destination)
            ) == -1)
        {
            perror("UDP transmission failed");
        }
        else
        {
            printf("[SIMULATOR] Sent: %s\n", message);
        }

        sequence++;

        sleep(2);
    }

    close(sock);

    return EXIT_SUCCESS;
}
