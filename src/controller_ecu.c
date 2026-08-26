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


#define CAN_ID_VOLTAGE       0x100
#define CAN_ID_TEMPERATURE   0x101
#define CAN_ID_CURRENT       0x102

#define CAN_ID_STATUS        0x200
#define CAN_ID_COOLING       0x201
#define CAN_ID_CHARGE        0x202
#define CAN_ID_HEARTBEAT     0x203
#define CAN_ID_FAULT         0x300


#define TEMP_HIGH_LIMIT      60.0
#define VOLTAGE_HIGH_LIMIT   4.20
#define CURRENT_HIGH_LIMIT   40.0


static int can_socket_setup(void)
{
    int sock;
    struct ifreq ifr;
    struct sockaddr_can addr;

    sock = socket(PF_CAN, SOCK_RAW, CAN_RAW);

    if (sock < 0)
    {
        perror("Controller ECU: socket");
        exit(EXIT_FAILURE);
    }

    strcpy(ifr.ifr_name, CAN_INTERFACE);

    if (ioctl(sock, SIOCGIFINDEX, &ifr) < 0)
    {
        perror("Controller ECU: ioctl");
        exit(EXIT_FAILURE);
    }

    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;

    if (bind(sock,
             (struct sockaddr *)&addr,
             sizeof(addr)) < 0)
    {
        perror("Controller ECU: bind");
        exit(EXIT_FAILURE);
    }

    return sock;
}


static void send_frame(int sock,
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
        perror("Controller ECU: write");
    }
}


int main(void)
{
    int sock;

    struct can_frame frame;

    double voltage = 3.70;
    double temperature = 30.0;
    double current = 20.0;

    double soc = 80.0;
    double soh = 98.0;

    int cooling = 0;
    int charging = 1;

    time_t last_status = 0;


    sock = can_socket_setup();

    printf("Controller ECU started on %s\n",
           CAN_INTERFACE);


    /*
     * Use a receive timeout so the controller
     * can continue performing control tasks.
     */

    struct timeval tv;

    tv.tv_sec = 0;
    tv.tv_usec = 100000;

    setsockopt(sock,
               SOL_SOCKET,
               SO_RCVTIMEO,
               &tv,
               sizeof(tv));


    while (1)
    {
        int n;

        n = read(sock,
                 &frame,
                 sizeof(frame));


        /*
         * Process received sensor messages.
         */

        if (n >= 0)
        {
            if (frame.can_id == CAN_ID_VOLTAGE &&
                frame.can_dlc >= 2)
            {
                uint16_t raw;

                raw =
                    ((uint16_t)frame.data[0] << 8)
                    | frame.data[1];

                voltage = raw / 1000.0;
            }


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
        }


        /*
         * ----------------------------------
         * Battery safety logic
         * ----------------------------------
         */

        int fault = 0;


        /*
         * Overtemperature
         */

        if (temperature > TEMP_HIGH_LIMIT)
        {
            fault = 1;

            cooling = 2;
            charging = 0;

            printf("FAULT: Overtemperature\n");
        }


        /*
         * Overvoltage
         */

        else if (voltage > VOLTAGE_HIGH_LIMIT)
        {
            fault = 2;

            cooling = 0;
            charging = 0;

            printf("FAULT: Overvoltage\n");
        }


        /*
         * Overcurrent
         */

        else if (current > CURRENT_HIGH_LIMIT)
        {
            fault = 3;

            cooling = 2;
            charging = 0;

            printf("FAULT: Overcurrent\n");
        }


        /*
         * Normal operation
         */

        else
        {
            cooling = 0;
            charging = 1;
        }


        /*
         * Simple SOC simulation.
         */

        if (charging)
        {
            soc += 0.01;
        }
        else
        {
            soc -= 0.005;
        }


        if (soc > 100.0)
        {
            soc = 100.0;
        }

        if (soc < 0.0)
        {
            soc = 0.0;
        }


        /*
         * ----------------------------------
         * Send Battery Status
         *
         * 0x200
         *
         * Byte 0-1 = SOC x10
         * Byte 2-3 = SOH x10
         * Byte 4   = Fault
         * ----------------------------------
         */

        time_t now = time(NULL);

        if (now != last_status)
        {
            uint16_t soc_raw;
            uint16_t soh_raw;

            uint8_t data[8] = {0};

            soc_raw =
                (uint16_t)(soc * 10.0);

            soh_raw =
                (uint16_t)(soh * 10.0);


            data[0] = soc_raw >> 8;
            data[1] = soc_raw & 0xFF;

            data[2] = soh_raw >> 8;
            data[3] = soh_raw & 0xFF;

            data[4] = fault;


            send_frame(sock,
                       CAN_ID_STATUS,
                       data,
                       5);


            /*
             * Cooling command
             *
             * 0 = OFF
             * 1 = LOW
             * 2 = HIGH
             */

            data[0] = cooling;

            send_frame(sock,
                       CAN_ID_COOLING,
                       data,
                       1);


            /*
             * Charge command
             *
             * 0 = OFF
             * 1 = ON
             */

            data[0] = charging;

            send_frame(sock,
                       CAN_ID_CHARGE,
                       data,
                       1);


            /*
             * Controller heartbeat
             */

            data[0] = 1;

            send_frame(sock,
                       CAN_ID_HEARTBEAT,
                       data,
                       1);


            /*
             * Fault event
             */

            if (fault != 0)
            {
                data[0] = fault;

                send_frame(sock,
                           CAN_ID_FAULT,
                           data,
                           1);
            }


            last_status = now;


            printf("SOC: %.1f %% | "
                   "SOH: %.1f %% | "
                   "Cooling: %s | "
                   "Charging: %s\n",
                   soc,
                   soh,
                   cooling == 2 ? "HIGH" :
                   cooling == 1 ? "LOW" : "OFF",
                   charging ? "ON" : "OFF");

            fflush(stdout);
        }
    }


    close(sock);

    return 0;
}
