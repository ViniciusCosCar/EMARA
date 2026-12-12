#include "GNSS_DATA.hpp"
#include "Arduino.h"
#include "LoRa.hpp"
#include "packet.hpp"
#include "trajectory.hpp"
#include <stdio.h>

using namespace Packet;
using namespace Trajectory;

#define SEND_INTERVAL_MS 500

GNSS_DATA gnss;
GNSSPosition pos;
uint8_t buffer[MAX_PACKET_SIZE];

void setup()
{
        Serial.begin(9600);

        auto cfg = M5.config();
        M5.begin(cfg);

        gnss.beginGPS();
        Serial.println("GPS initialization was a success");

        if (!LoRa_init())
        {
                Serial.println("LoRa initialization failed");
                while (true) delay(1000);
        }
        Serial.println("LoRa initialization was a success");
}

void loop()
{
       // M5.update();

        if (!gnss.readPosition())
        {
                Serial.println("GNSS: No data");
                
        }
        pos = gnss.getPosition();

        telemetry_packet_t telemetry(pos.latitude, pos.longitude);

        size_t size = telemetry.serialize(buffer, sizeof buffer);
        if (size == 0)
        {
                Serial.println("Serialization failed");
        }
        else if (LoRa_send_chunk(buffer, size) == size)
        {
                Serial.println("Telemetry:");
                telemetry.print();
                Serial.printf("Latitude: %.7f\n", pos.latitude);
                Serial.printf("Longitude: %.7f\n", pos.longitude);
                
        }
        else
        {
                Serial.println("LoRa transmission failed");
        }

        delay(SEND_INTERVAL_MS);
}