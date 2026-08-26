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


#define CAN_ID_TEMPERATURE   0x101
#define CAN_ID_SENSOR_HB     0x103
#define CAN_ID_CONTROLLER_HB 0x203

#define CAN_ID_FAULT         0x300


#define TIMEOUT_SECONDS 1.0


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
        perror("Diagnostic ECU: socket");
        exit(EXIT_FAILURE);
    }


    strcpy(ifr.ifr_name,
           CAN_INTERFACE);


    if (ioctl(sock,
              SIOCGIFINDEX,
              &ifr) < 0)
    {
        perror("Diagnostic ECU: ioctl");
        exit(EXIT_FAILURE);
    }


    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;


    if (bind(sock,
             (struct sockaddr *)&addr,
             sizeof(addr)) < 0)
    {
        perror("Diagnostic ECU: bind");
        exit(EXIT_FAILURE);
    }


    return sock;
}


static void log_event(const char *message)
{
    FILE *file;

    time_t now;

    struct tm *time_info;

    char timestamp[64];


    file = fopen("logs/diagnostic_log.csv",
                 "a");


    if (file == NULL)
    {
        perror("Diagnostic log");
        return;
    }


    now = time(NULL);

    time_info = localtime(&now);


    strftime(timestamp,
             sizeof(timestamp),
             "%Y-%m-%d %H:%M:%S",
             time_info);


    fprintf(file,
            "%s,%s\n",
            timestamp,
            message);


    fclose(file);
}


int main(void)
{
    int sock;

    struct can_frame frame;

    struct timeval tv;


    struct timespec last_sensor_hb;
    struct timespec last_controller_hb;


    int sensor_online = 0;
    int controller_online = 0;


    sock = can_socket_setup();


    /*
     * 100 ms receive timeout.
     */

    tv.tv_sec = 0;
    tv.tv_usec = 100000;


    setsockopt(sock,
               SOL_SOCKET,
               SO_RCVTIMEO,
               &tv,
               sizeof(tv));


    clock_gettime(CLOCK_MONOTONIC,
                  &last_sensor_hb);

    clock_gettime(CLOCK_MONOTONIC,
                  &last_controller_hb);


    printf("Diagnostic ECU started on %s\n",
           CAN_INTERFACE);


    while (1)
    {
        int n;


        n = read(sock,
                 &frame,
                 sizeof(frame));


        if (n >= 0)
        {
            /*
             * Sensor heartbeat
             */

            if (frame.can_id == CAN_ID_SENSOR_HB)
            {
                if (!sensor_online)
                {
                    printf("INFO: Sensor ECU ONLINE\n");

                    log_event("Sensor ECU ONLINE");
                }

                sensor_online = 1;

                clock_gettime(CLOCK_MONOTONIC,
                              &last_sensor_hb);
            }


            /*
             * Controller heartbeat
             */

            else if (frame.can_id == CAN_ID_CONTROLLER_HB)
            {
                if (!controller_online)
                {
                    printf("INFO: Controller ECU ONLINE\n");

                    log_event("Controller ECU ONLINE");
                }

                controller_online = 1;

                clock_gettime(CLOCK_MONOTONIC,
                              &last_controller_hb);
            }


            /*
             * Temperature monitoring
             */

            else if (frame.can_id == CAN_ID_TEMPERATURE &&
                     frame.can_dlc >= 2)
            {
                int16_t raw;

                double temperature;


                raw =
                    (int16_t)
                    (((uint16_t)frame.data[0] << 8)
                    | frame.data[1]);


                temperature =
                    raw / 10.0;


                if (temperature > 60.0)
                {
                    printf("WARNING: "
                           "High Battery Temperature: "
                           "%.1f C\n",
                           temperature);

                    log_event("High Battery Temperature");
                }
            }


            /*
             * Controller fault message
             */

            else if (frame.can_id == CAN_ID_FAULT &&
                     frame.can_dlc >= 1)
            {
                switch (frame.data[0])
                {
                    case 1:
                        printf("FAULT: "
                               "Overtemperature\n");

                        log_event("Overtemperature");
                        break;


                    case 2:
                        printf("FAULT: "
                               "Overvoltage\n");

                        log_event("Overvoltage");
                        break;


                    case 3:
                        printf("FAULT: "
                               "Overcurrent\n");

                        log_event("Overcurrent");
                        break;


                    default:
                        printf("FAULT: "
                               "Unknown battery fault\n");

                        log_event("Unknown battery fault");
                        break;
                }
            }
        }


        /*
         * --------------------------------
         * Check Sensor ECU timeout
         * --------------------------------
         */

        {
            struct timespec now;

            double elapsed;


            clock_gettime(CLOCK_MONOTONIC,
                          &now);


            elapsed =
                (now.tv_sec -
                 last_sensor_hb.tv_sec)
                +
                (now.tv_nsec -
                 last_sensor_hb.tv_nsec)
                / 1000000000.0;


            if (elapsed > TIMEOUT_SECONDS &&
                sensor_online)
            {
                sensor_online = 0;


                printf("WARNING: "
                       "Sensor ECU Timeout\n");


                log_event("Sensor ECU TIMEOUT");
            }
        }


        /*
         * --------------------------------
         * Check Controller ECU timeout
         * --------------------------------
         */

        {
            struct timespec now;

            double elapsed;


            clock_gettime(CLOCK_MONOTONIC,
                          &now);


            elapsed =
                (now.tv_sec -
                 last_controller_hb.tv_sec)
                +
                (now.tv_nsec -
                 last_controller_hb.tv_nsec)
                / 1000000000.0;


            if (elapsed > TIMEOUT_SECONDS &&
                controller_online)
            {
                controller_online = 0;


                printf("WARNING: "
                       "Controller ECU Timeout\n");


                log_event("Controller ECU TIMEOUT");
            }
        }
    }


    close(sock);

    return 0;
}
