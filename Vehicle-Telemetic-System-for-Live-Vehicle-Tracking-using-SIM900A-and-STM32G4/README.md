# Vehicle-Telemetic-System-for-Live-Vehicle-Tracking-using-SIM900A-and-STM32G4
This project focuses on interfacing a GSM SIM900A module with an STM32G491RE to obtain the time and coordinates from 2G Cellular towers and send the real-time data to a webhook platform which can be used to create a graph or an IoT dashboard for vehicle telemetry.

The SIM900A is primarily used to post the data from the other sensors to the webhhook dashboard.

A NEO 6M GPS Module is used to ping the GPS coordinates of the setup.

The CAN transceiver to simulate the CAN messages is yet to be selected.
