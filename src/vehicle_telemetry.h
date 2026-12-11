#ifndef VEHICLE_TELEMETRY_H
#define VEHICLE_TELEMETRY_H

#define VEHICLE_UDP_PORT 46000
#define VEHICLE_BUFFER_SIZE 256

typedef struct
{
    unsigned long sequence;

    double engine_temp;
    double coolant_temp;
    double battery_voltage;
    double oil_pressure;
    double vehicle_speed;

} VehicleTelemetry;

/* Receive and validate one telemetry message.
   Returns 0 on success, -1 on failure or timeout. */

int vehicle_telemetry_receive(VehicleTelemetry *data);

#endif