CC = gcc

CFLAGS = -Wall -Wextra -std=gnu11

SRC_DIR = src

TARGETS = \
	sensor_ecu \
	controller_ecu \
	actuator_ecu \
	diagnostic_ecu \
	dashboard_ecu

all: $(TARGETS)

sensor_ecu: $(SRC_DIR)/sensor_ecu.c
	$(CC) $(CFLAGS) $< -o $@

controller_ecu: $(SRC_DIR)/controller_ecu.c
	$(CC) $(CFLAGS) $< -o $@

actuator_ecu: $(SRC_DIR)/actuator_ecu.c
	$(CC) $(CFLAGS) $< -o $@

diagnostic_ecu: $(SRC_DIR)/diagnostic_ecu.c
	$(CC) $(CFLAGS) $< -o $@

dashboard_ecu: $(SRC_DIR)/dashboard_ecu.c
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -f $(TARGETS)

.PHONY: all clean
