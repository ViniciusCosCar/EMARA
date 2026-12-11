#include <GNSS_DATA.hpp>

CORE2_IMU imu;
GNSS_DATA gnss;

void setup()
{
  auto cfg = M5.config();
  M5.begin(cfg);

  Serial.begin(115200);
  delay(100);
  gnss.beginGPS();

  Serial.println("Sistema inicializado.");
  
}

void loop()
{
  M5.update();
    
  if (imu.readIMU())
  {
    IMUData data = imu.getData();

    Serial.printf("Accel: %.2f, %.2f, %.2f\n",
                  data.acceleration.x,
                  data.acceleration.y,
                  data.acceleration.z);
  }

  if (gnss.readPosition())
  {
    GNSSPosition position = gnss.getPosition();

   Serial.printf("Latitude: %.6f\n", position.latitude);
   Serial.printf("Longitude: %.6f\n", position.longitude);
  }
  else
  {
    Serial.println("GNSS: sem posiçao (sem fix ou sem  dados)");
  }
}

