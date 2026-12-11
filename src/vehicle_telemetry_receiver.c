#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <errno.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/time.h>
#include <unistd.h>

#include "vehicle_telemetry.h"

static int receiver_socket = -1;
static unsigned long last_sequence = 0;

static int initialize_receiver(void)
{
    struct sockaddr_in address;
    struct timeval timeout;

    receiver_socket = socket(AF_INET, SOCK_DGRAM, 0);

    if (receiver_socket == -1)
    {
        perror("[RECEIVER] Socket creation failed");
        return -1;
    }

    memset(&address, 0, sizeof(address));

    address.sin_family = AF_INET;
    address.sin_port = htons(VEHICLE_UDP_PORT);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (bind(
            receiver_socket,
            (struct sockaddr *)&address,
            sizeof(address)
        ) == -1)
    {
        perror("[RECEIVER] Bind failed");
        close(receiver_socket);
        receiver_socket = -1;
        return -1;
    }

    timeout.tv_sec = 5;
    timeout.tv_usec = 0;

    if (setsockopt(
            receiver_socket,
            SOL_SOCKET,
            SO_RCVTIMEO,
            &timeout,
            sizeof(timeout)
        ) == -1)
    {
        perror("[RECEIVER] Timeout configuration failed");
        close(receiver_socket);
        receiver_socket = -1;
        return -1;
    }

    printf("[RECEIVER] Listening on localhost UDP port %d\n",
           VEHICLE_UDP_PORT);

    return 0;
}

int vehicle_telemetry_receive(VehicleTelemetry *data)
{
    char buffer[VEHICLE_BUFFER_SIZE];

    ssize_t received;
    int fields;
    int consumed = 0;
    char *remaining;

    if (data == NULL)
        return -1;

    if (receiver_socket == -1)
    {
        if (initialize_receiver() == -1)
            return -1;
    }

    received = recvfrom(
        receiver_socket,
        buffer,
        sizeof(buffer) - 1,
        0,
        NULL,
        NULL
    );

    if (received < 0)
    {
        if (errno == EAGAIN || errno == EWOULDBLOCK)
        {
            printf("[RECEIVER] ERROR: Telemetry timeout.\n");
            printf("[RECEIVER] No telemetry received within 5 seconds.\n");
        }
        else
        {
            perror("[RECEIVER] Receive failed");
        }

        return -1;
    }

    if (received == 0)
    {
        printf("[RECEIVER] Empty telemetry message.\n");
        return -1;
    }

    buffer[received] = '\0';

    fields = sscanf(
        buffer,
        "%lu,%lf,%lf,%lf,%lf,%lf%n",
        &data->sequence,
        &data->engine_temp,
        &data->coolant_temp,
        &data->battery_voltage,
        &data->oil_pressure,
        &data->vehicle_speed,
        &consumed
    );

    if (fields != 6)
    {
        printf("[RECEIVER] Invalid telemetry format: %s\n", buffer);
        return -1;
    }

    remaining = buffer + consumed;

    while (*remaining != '\0')
    {
        if (!isspace((unsigned char)*remaining))
        {
            printf("[RECEIVER] Unexpected trailing data.\n");
            return -1;
        }

        remaining++;
    }

    if (!isfinite(data->engine_temp) ||
        !isfinite(data->coolant_temp) ||
        !isfinite(data->battery_voltage) ||
        !isfinite(data->oil_pressure) ||
        !isfinite(data->vehicle_speed))
    {
        printf("[RECEIVER] Non-finite telemetry value rejected.\n");
        return -1;
    }

    if (data->sequence == 0 ||
        data->engine_temp < 0.0 ||
        data->engine_temp > 250.0 ||
        data->coolant_temp < 0.0 ||
        data->coolant_temp > 200.0 ||
        data->battery_voltage < 0.0 ||
        data->battery_voltage > 20.0 ||
        data->oil_pressure < 0.0 ||
        data->oil_pressure > 150.0 ||
        data->vehicle_speed < 0.0 ||
        data->vehicle_speed > 400.0)
    {
        printf("[RECEIVER] Telemetry values outside valid ranges.\n");
        return -1;
    }

    if (data->sequence <= last_sequence)
    {
        printf("[RECEIVER] Duplicate or outdated telemetry rejected.\n");
        printf("[RECEIVER] Received sequence: %lu | Last accepted: %lu\n",
               data->sequence, last_sequence);

        return -1;
    }

    last_sequence = data->sequence;

    printf("[RECEIVER] Valid telemetry accepted. Sequence: %lu\n",
           data->sequence);

    return 0;
}