#include  "GNSS_DATA.hpp"

#define RX_PIN  13
#define TX_PIN  14

void GNSS_DATA::beginGPS() 
{
    GNSSSerial.begin(38400, SERIAL_8N1, RX_PIN, TX_PIN);
}

bool GNSS_DATA::readPosition()
{
  while (GNSSSerial.available()) {
        gps.encode(GNSSSerial.read());
    }

    if (gps.location.isValid() && gps.location.isUpdated()) {
        position.latitude = gps.location.lat();
        position.longitude = gps.location.lng();
        return true;
    }
    return false;
}

GNSSPosition GNSS_DATA::getPosition() const
{
    return position;
}


bool CORE2_IMU::readIMU()
{
    if (!M5.Imu.update())
        return false;

    auto imu = M5.Imu.getImuData();

    data.acceleration = {
        imu.accel.x,
        imu.accel.y,
        imu.accel.z
    };

    return true;
}

IMUData CORE2_IMU::getData() const
{
    return data;
}
