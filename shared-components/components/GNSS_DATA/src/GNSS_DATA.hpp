#pragma once

#include <Arduino.h>
#include "BMI270.h"
#include <Wire.h>
#include <tinyGPSPlus.h>
#include <M5Unified.h>

struct GNSSPosition
{
  double latitude = 0.0;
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
};

class GNSS_DATA
{
  private:
    GNSSPosition position;
    

    BMI270::BMI270 bmi270;
    TinyGPSPlus gps;
    HardwareSerial GNSSSerial{1};

  public:
      void beginGPS();

      
      bool readPosition();

      GNSSPosition getPosition() const;



class CORE2_IMU
{
  private:
    IMUData data;

  public:
    bool readIMU();

    IMUData getData() const;
};
