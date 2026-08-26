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

#define CAN_ID_COOLING 0x201
#define CAN_ID_CHARGE  0x202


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
        perror("Actuator ECU: socket");
        exit(EXIT_FAILURE);
    }


    strcpy(ifr.ifr_name,
           CAN_INTERFACE);


    if (ioctl(sock,
              SIOCGIFINDEX,
              &ifr) < 0)
    {
        perror("Actuator ECU: ioctl");
        exit(EXIT_FAILURE);
    }


    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;


    if (bind(sock,
             (struct sockaddr *)&addr,
             sizeof(addr)) < 0)
    {
        perror("Actuator ECU: bind");
        exit(EXIT_FAILURE);
    }


    return sock;
}


int main(void)
{
    int sock;

    struct can_frame frame;

    int cooling = 0;
    int charging = 0;


    sock = can_socket_setup();


    printf("Actuator ECU started on %s\n",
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
         * Cooling command
         */

        if (frame.can_id == CAN_ID_COOLING &&
            frame.can_dlc >= 1)
        {
            cooling = frame.data[0];


            if (cooling == 0)
            {
                printf("Cooling Fan : OFF\n");
            }

            else if (cooling == 1)
            {
                printf("Cooling Fan : LOW\n");
            }

            else
            {
                printf("Cooling Fan : HIGH\n");
            }
        }


        /*
         * Charging command
         */

        else if (frame.can_id == CAN_ID_CHARGE &&
                 frame.can_dlc >= 1)
        {
            charging = frame.data[0];


            if (charging)
            {
                printf("Charger     : ENABLED\n");
            }
            else
            {
                printf("Charger     : DISABLED\n");
            }
        }


        fflush(stdout);
    }


    close(sock);

    return 0;
}
