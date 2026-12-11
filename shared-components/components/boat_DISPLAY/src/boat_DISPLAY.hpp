#pragma once 

#include "GNSS_DATA.hpp"

class  boat_DISPLAY
{
  private:
    void drawHeader(const char *title, uint16_t color);
    void drawGnssSection(int y);
    void drawImuSection(int y);
    void drawScreen();
 
    M5Canvas _canvas;
 
    IMUData _imu;
    GNSSPosition _gnss;
 
    uint32_t _lastFixMs;
    uint32_t _lastDrawMs;
 
    static constexpr uint32_t FIX_TIMEOUT_MS = 3000;   
    static constexpr uint32_t DRAW_PERIOD_MS = 200;   
  
  public:
    boat_DISPLAY();
 
    bool begin(uint8_t rotation = 1);
 
    void setIMU(const IMUData &data);
    void setGNSS(const GNSSPosition &position);
 
    void update();
};
