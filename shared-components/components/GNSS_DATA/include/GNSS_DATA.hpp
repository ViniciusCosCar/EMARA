#pragma once

#include "BMI270.h"
#include <Arduino.h>
#include <M5Unified.h>
#include <TinyGPSPlus.h>
#include <Wire.h>

struct GNSSPosition
{
        double latitude  = 0.0;
        double longitude = 0.0;
};

struct Vector3
{
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
};

struct IMUData
{
        Vector3 acceleration;
        Vector3 gyroscope;
};

class GNSS_DATA
{
      private:
        GNSSPosition position;

        Vector3 magneticField;

        BMI270::BMI270 bmi270;
        TinyGPSPlus gps;
        HardwareSerial GNSSSerial{1};

      public:
        void beginGPS();
        bool beginMagnetometer();

        bool readPosition();
        bool readMagneticField();

        GNSSPosition getPosition() const;
        Vector3 getMagneticField() const;
};

class CORE2_IMU
{
      private:
        IMUData data;

      public:
        bool readIMU();

        IMUData getData() const;
};
