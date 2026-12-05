#include <M5Unified.h>
#include "GNSS.hpp"

CORE2_IMU imu;
GNSS_DATA gnss;

void setup()
{
    auto cfg = M5.config();
    M5.begin(cfg);

    Serial.begin(115200);

    gnss.beginGPS();

    if (!gnss.beginMagnetometer())
        Serial.println("Erro ao inicializar magnetometro.");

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

        Serial.printf("Gyro: %.2f, %.2f, %.2f\n",
                      data.gyroscope.x,
                      data.gyroscope.y,
                      data.gyroscope.z);
    }

    if (gnss.readPosition())
    {
        GNSSPosition position = gnss.getPosition();

        Serial.printf("Latitude: %.6f\n", position.latitude);
        Serial.printf("Longitude: %.6f\n", position.longitude);
    }
    if (gnss.readMagneticField())
    {
        Vector3 mag = gnss.getMagneticField();

        Serial.printf("Magnetometer: %.2f, %.2f, %.2f\n",
                      mag.x, mag.y, mag.z);
    }

    delay(10);
}

