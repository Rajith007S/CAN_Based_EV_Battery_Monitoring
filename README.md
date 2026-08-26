# CAN-Based EV Battery Monitoring System

## Overview

This project implements a distributed EV battery monitoring and control system using Linux SocketCAN.

The system consists of multiple independent software ECUs communicating through a virtual CAN interface (`vcan0`).

No physical CAN hardware is required.

## System Architecture

```text
                 SocketCAN / vcan0
                       |
       ┌───────────────┼────────────────┐
       │               │                │
       ▼               ▼                ▼
 Sensor ECU      Controller ECU    Diagnostic ECU
       │               │                │
       │               ▼                │
       │          Actuator ECU           │
       │                                 │
       └──────────── CAN ────────────────┘
                       |
                       ▼
                 Dashboard ECU
ECUs
Sensor ECU

Generates simulated:

Cell voltage
Battery temperature
Battery current
Sensor heartbeat
Controller ECU

Processes battery measurements and determines:

SOC
SOH
Charging permission
Cooling requirement
Battery faults
Actuator ECU

Simulates:

Cooling fan
Charger
Contactor
Diagnostic ECU

Monitors:

ECU heartbeats
Missing messages
Invalid sensor values
Battery faults
Node failures
Recovery
Dashboard ECU

Displays:

Battery measurements
SOC/SOH
Actuator state
Fault information
System status
CAN Network
CAN ID	Message	Transmitter	Receiver	Type
0x100	Cell Voltage	Sensor	Controller, Diagnostic	Periodic
0x101	Temperature	Sensor	Controller, Diagnostic	Periodic
0x102	Battery Current	Sensor	Controller, Diagnostic	Periodic
0x103	Sensor Heartbeat	Sensor	Diagnostic	Periodic
0x200	Battery Status	Controller	Dashboard, Diagnostic	Periodic
0x201	Cooling Command	Controller	Actuator	Periodic
0x202	Charge Command	Controller	Actuator	Periodic
0x203	Controller Heartbeat	Controller	Diagnostic	Periodic
0x300	Battery Fault	Controller	Diagnostic, Dashboard	Event
0x301	Diagnostic Status	Diagnostic	Dashboard	Event
