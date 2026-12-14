#include "Arduino.h"
#include "LoRa.hpp"

uint8_t buffer[256];

void loop()
{
        int received = LoRa_receive(buffer, sizeof(buffer));

        if (received > 0)
        {
                Serial.printf("Received %d bytes:\n", received);

                for (int i = 0; i < received; i++)
                {
                        Serial.printf("%02X ", buffer[i]);
                }

                Serial.println("\n----------");
        }
}

extern "C" void app_main(void)
{
        initArduino();
        Serial.begin(115200);

        if (!LoRa_init())
                Serial.println("Lora initialization failed");

        else
                Serial.println("Lora initialization was a sucess");

        while (true)
        {
                loop();
                delay(500);
        }
}
