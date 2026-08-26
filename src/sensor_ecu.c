#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <time.h>

#include <sys/socket.h>
#include <sys/ioctl.h>

#include <linux/can.h>
#include <linux/can/raw.h>

#include <net/if.h>


#define CAN_INTERFACE "vcan0"

#define CAN_ID_VOLTAGE     0x100
#define CAN_ID_TEMPERATURE 0x101
#define CAN_ID_CURRENT     0x102
#define CAN_ID_HEARTBEAT   0x103


static int can_socket_setup(void)
{
    int sock;
    struct ifreq ifr;
    struct sockaddr_can addr;

    sock = socket(PF_CAN, SOCK_RAW, CAN_RAW);

    if (sock < 0)
    {
        perror("Sensor ECU: socket");
        exit(EXIT_FAILURE);
    }

    strcpy(ifr.ifr_name, CAN_INTERFACE);

    if (ioctl(sock, SIOCGIFINDEX, &ifr) < 0)
    {
        perror("Sensor ECU: ioctl");
        close(sock);
        exit(EXIT_FAILURE);
    }

    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;

    if (bind(sock,
             (struct sockaddr *)&addr,
             sizeof(addr)) < 0)
    {
        perror("Sensor ECU: bind");
        close(sock);
        exit(EXIT_FAILURE);
    }

    return sock;
}


static int send_message(int sock,
                        uint32_t id,
                        uint8_t *data,
                        uint8_t length)
{
    struct can_frame frame;

    memset(&frame, 0, sizeof(frame));

    frame.can_id = id;
    frame.can_dlc = length;

    memcpy(frame.data, data, length);

    if (write(sock, &frame, CAN_MTU) != CAN_MTU)
    {
        perror("Sensor ECU: write");
        return -1;
    }

    return 0;
}


int main(void)
{
    int sock;

    double temperature = 30.0;
    double voltage = 3.70;
    double current = 20.0;

    int direction = 1;

    sock = can_socket_setup();

    printf("Sensor ECU started on %s\n",
           CAN_INTERFACE);

    printf("Transmitting battery measurements...\n");

    while (1)
    {
        uint16_t voltage_raw;
        int16_t temperature_raw;
        int16_t current_raw;

        uint8_t data[8];


        /*
         * Slowly vary the simulated measurements.
         */

        voltage += 0.01 * direction;

        temperature += 0.1;

        current += 0.2;


        if (voltage >= 4.10)
        {
            direction = -1;
        }

        if (voltage <= 3.60)
        {
            direction = 1;
        }


        /*
         * Keep temperature within normal range.
         */

        if (temperature >= 40.0)
        {
            temperature = 30.0;
        }


        /*
         * Keep current within normal range.
         */

        if (current >= 30.0)
        {
            current = 10.0;
        }


        /*
         * 0x100 - Cell Voltage
         *
         * Resolution = 1 mV
         */

        voltage_raw = (uint16_t)(voltage * 1000.0);

        data[0] = (uint8_t)(voltage_raw >> 8);
        data[1] = (uint8_t)(voltage_raw & 0xFF);

        send_message(sock,
                     CAN_ID_VOLTAGE,
                     data,
                     2);


        /*
         * 0x101 - Temperature
         *
         * Resolution = 0.1 °C
         */

        temperature_raw =
            (int16_t)(temperature * 10.0);

        data[0] =
            (uint8_t)((uint16_t)temperature_raw >> 8);

        data[1] =
            (uint8_t)((uint16_t)temperature_raw & 0xFF);

        send_message(sock,
                     CAN_ID_TEMPERATURE,
                     data,
                     2);


        /*
         * 0x102 - Battery Current
         *
         * Resolution = 0.1 A
         */

        current_raw =
            (int16_t)(current * 10.0);

        data[0] =
            (uint8_t)((uint16_t)current_raw >> 8);

        data[1] =
            (uint8_t)((uint16_t)current_raw & 0xFF);

        send_message(sock,
                     CAN_ID_CURRENT,
                     data,
                     2);


        /*
         * 0x103 - Sensor Heartbeat
         */

        data[0] = 1;

        send_message(sock,
                     CAN_ID_HEARTBEAT,
                     data,
                     1);


        printf("Voltage: %.3f V | "
               "Temperature: %.1f C | "
               "Current: %.1f A\n",
               voltage,
               temperature,
               current);

        fflush(stdout);


        /*
         * 100 ms cycle
         */

        usleep(100000);
    }


    close(sock);

    return 0;
}
