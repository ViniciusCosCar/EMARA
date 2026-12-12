#include "LoRa.hpp"


void setup()
{
  Serial.begin(9600);
  auto cfg = M5.config();
  M5.begin(cfg);
  if(!LoRa_init())
  {
    Serial.println("Lora initialization failed");
    
  }
  else
    Serial.println("Lora initialization was a sucess");
} 

void loop()
{
  const char message[] = "Hello";
  size_t size = LoRa_send_chunk((const uint8_t *) message, sizeof(message));
  if(size > 0 )
  {
    Serial.println("The message was sent");
    Serial.print("Packet size: ");
    Serial.println(size);
  }
  delay(1000);
}


