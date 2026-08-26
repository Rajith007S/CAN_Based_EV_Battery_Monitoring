#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#include <sys/socket.h>
#include <sys/ioctl.h>

#include <linux/can.h>
#include <linux/can/raw.h>

#include <net/if.h>


#define CAN_INTERFACE "vcan0"


#define CAN_ID_VOLTAGE       0x100
#define CAN_ID_TEMPERATURE   0x101
#define CAN_ID_CURRENT       0x102

#define CAN_ID_STATUS        0x200
#define CAN_ID_COOLING       0x201
#define CAN_ID_CHARGE        0x202

#define CAN_ID_FAULT         0x300
#define CAN_ID_DIAGNOSTIC    0x301


static int can_socket_setup(void)
{
    int sock;

    struct ifreq ifr;
    struct sockaddr_can addr;


    sock = socket(PF_CAN,
                  SOCK_RAW,
                  CAN_RAW);


    if (sock < 0)
    {
        perror("Dashboard: socket");
        exit(EXIT_FAILURE);
    }


    strcpy(ifr.ifr_name,
           CAN_INTERFACE);


    if (ioctl(sock,
              SIOCGIFINDEX,
              &ifr) < 0)
    {
        perror("Dashboard: ioctl");
        exit(EXIT_FAILURE);
    }


    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;


    if (bind(sock,
             (struct sockaddr *)&addr,
             sizeof(addr)) < 0)
    {
        perror("Dashboard: bind");
        exit(EXIT_FAILURE);
    }


    return sock;
}


static void display(double voltage,
                    double temperature,
                    double current,
                    double soc,
                    double soh,
                    int cooling,
                    int charging,
                    int fault)
{
    printf("\033[2J");
    printf("\033[H");


    printf("========================================\n");
    printf("       EV BATTERY MONITORING SYSTEM\n");
    printf("========================================\n");


    printf("\n");


    printf("Battery Measurements\n");

    printf("----------------------------------------\n");

    printf("Cell Voltage       : %.3f V\n",
           voltage);

    printf("Temperature        : %.1f C\n",
           temperature);

    printf("Battery Current    : %.1f A\n",
           current);


    printf("\n");


    printf("Battery Status\n");

    printf("----------------------------------------\n");

    printf("SOC                : %.1f %%\n",
           soc);

    printf("SOH                : %.1f %%\n",
           soh);


    printf("\n");


    printf("Actuator Status\n");

    printf("----------------------------------------\n");


    if (cooling == 0)
    {
        printf("Cooling Fan        : OFF\n");
    }

    else if (cooling == 1)
    {
        printf("Cooling Fan        : LOW\n");
    }

    else
    {
        printf("Cooling Fan        : HIGH\n");
    }


    printf("Charging           : %s\n",
           charging ? "ENABLED" : "DISABLED");


    printf("\n");


    printf("System Status\n");

    printf("----------------------------------------\n");


    if (fault == 0)
    {
        printf("Status             : NORMAL\n");
    }

    else if (fault == 1)
    {
        printf("Status             : OVER TEMPERATURE\n");
    }

    else if (fault == 2)
    {
        printf("Status             : OVER VOLTAGE\n");
    }

    else if (fault == 3)
    {
        printf("Status             : OVER CURRENT\n");
    }

    else
    {
        printf("Status             : UNKNOWN FAULT\n");
    }


    printf("========================================\n");

    fflush(stdout);
}


int main(void)
{
    int sock;

    struct can_frame frame;


    double voltage = 0.0;
    double temperature = 0.0;
    double current = 0.0;

    double soc = 0.0;
    double soh = 0.0;

    int cooling = 0;
    int charging = 0;

    int fault = 0;


    sock = can_socket_setup();


    printf("Dashboard ECU started on %s\n",
           CAN_INTERFACE);


    while (1)
    {
        int n;


        n = read(sock,
                 &frame,
                 sizeof(frame));


        if (n < 0)
        {
            continue;
        }


        /*
         * Voltage
         */

        if (frame.can_id == CAN_ID_VOLTAGE &&
            frame.can_dlc >= 2)
        {
            uint16_t raw;

            raw =
                ((uint16_t)frame.data[0] << 8)
                | frame.data[1];

            voltage = raw / 1000.0;
        }


        /*
         * Temperature
         */

        else if (frame.can_id == CAN_ID_TEMPERATURE &&
                 frame.can_dlc >= 2)
        {
            int16_t raw;

            raw =
                (int16_t)
                (((uint16_t)frame.data[0] << 8)
                | frame.data[1]);

            temperature = raw / 10.0;
        }


        /*
         * Current
         */

        else if (frame.can_id == CAN_ID_CURRENT &&
                 frame.can_dlc >= 2)
        {
            int16_t raw;

            raw =
                (int16_t)
                (((uint16_t)frame.data[0] << 8)
                | frame.data[1]);

            current = raw / 10.0;
        }


        /*
         * Battery status
         */

        else if (frame.can_id == CAN_ID_STATUS &&
                 frame.can_dlc >= 5)
        {
            uint16_t soc_raw;
            uint16_t soh_raw;


            soc_raw =
                ((uint16_t)frame.data[0] << 8)
                | frame.data[1];


            soh_raw =
                ((uint16_t)frame.data[2] << 8)
                | frame.data[3];


            soc = soc_raw / 10.0;
            soh = soh_raw / 10.0;

            fault = frame.data[4];
        }


        /*
         * Cooling
         */

        else if (frame.can_id == CAN_ID_COOLING &&
                 frame.can_dlc >= 1)
        {
            cooling = frame.data[0];
        }


        /*
         * Charging
         */

        else if (frame.can_id == CAN_ID_CHARGE &&
                 frame.can_dlc >= 1)
        {
            charging = frame.data[0];
        }


        /*
         * Battery fault
         */

        else if (frame.can_id == CAN_ID_FAULT &&
                 frame.can_dlc >= 1)
        {
            fault = frame.data[0];
        }


        /*
         * Display
         */

        display(voltage,
                temperature,
                current,
                soc,
                soh,
                cooling,
                charging,
                fault);
    }


    close(sock);

    return 0;
}

