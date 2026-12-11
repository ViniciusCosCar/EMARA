#include "boat_DISPLAY.hpp"
 
CORE2_IMU imu;
GNSS_DATA gnss;
boat_DISPLAY display;
 
void setup()
{
    auto cfg = M5.config();
    M5.begin(cfg);
 
    Serial.begin(115200);
    delay(100);
 
    display.begin();
    gnss.beginGPS();
 
    Serial.println("Sistema inicializado.");
}
 
void loop()
{
    M5.update();
 
    if (imu.readIMU())
        display.setIMU(imu.getData());
 
    if (gnss.readPosition())
        display.setGNSS(gnss.getPosition());
 
    display.update();
 
    delay(5);
}
