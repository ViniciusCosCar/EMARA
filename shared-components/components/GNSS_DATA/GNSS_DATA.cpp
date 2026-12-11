#include "GNSS_DATA.hpp"

#define BMI270_SENSOR_ADDR 0x68
#define RX_PIN 27
#define TX_PIN 19

bool GNSS_DATA::beginMagnetometer()
{
        Wire.begin(21, 22, 100000);

        if (!bmi270.init(Wire, BMI270_SENSOR_ADDR)) return false;

        // Verify that the BMM150 was initialized
        if (!bmi270.bmm150isEnabled()) return false;

        return true;
}

bool GNSS_DATA::readMagneticField()
{
        if (!bmi270.magneticFieldAvailable()) return false;

        int16_t x, y, z;

        if (!bmi270.readMagneticField(x, y, z)) return false;

        magneticField.x = static_cast<float>(x);
        magneticField.y = static_cast<float>(y);
        magneticField.z = static_cast<float>(z);

        return true;
}

Vector3 GNSS_DATA::getMagneticField() const { return magneticField; }

void GNSS_DATA::beginGPS() { GNSSSerial.begin(38400, SERIAL_8N1, RX_PIN, TX_PIN); }

bool GNSS_DATA::readPosition()
{
        while (GNSSSerial.available())
        {
                gps.encode(GNSSSerial.read());
        }

        if (gps.location.isValid())
        {
                position.latitude  = gps.location.lat();
                position.longitude = gps.location.lng();
                return true;
        }
        return false;
}

GNSSPosition GNSS_DATA::getPosition() const { return position; }

bool CORE2_IMU::readIMU()
{
        if (!M5.Imu.update()) return false;

        auto imu = M5.Imu.getImuData();

        data.acceleration = {imu.accel.x, imu.accel.y, imu.accel.z};

        data.gyroscope = {imu.gyro.x, imu.gyro.y, imu.gyro.z};

        return true;
}

IMUData CORE2_IMU::getData() const { return data; }
