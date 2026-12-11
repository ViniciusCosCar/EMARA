#include "DISPLAY_MANAGER.hpp"
#include <math.h>

boat_DISPLAY::boat_DISPLAY()
    : _canvas(&M5.Display),
      _lastFixMs(0),
      _lastDrawMs(0),
{
}

bool boat_DISPLAY::begin(uint8_t rotation)
{
    M5.Display.setRotation(rotation);
    _canvas.setPsram(true);
    return _canvas.createSprite(M5.Display.width(), M5.Display.height()) != nullptr;
}


void boat_DISPLAY::setIMU(const IMUData &data)
{
    _imu = data;

    float ax = data.acceleration.x;
    float ay = data.acceleration.y;
    float az = data.acceleration.z;
}

void boat_DISPLAY::setGNSS(const GNSSPosition &position)
{
    _gnss = position;
    _lastFixMs = millis();
}



void boat_DISPLAY::drawHeader(const char *title, uint16_t color)
{
    _canvas.fillRect(0, 0, 320, 24, color);
    _canvas.setTextColor(WHITE, color);
    _canvas.setTextSize(2);
    _canvas.setCursor(6, 4);
    _canvas.print(title);
}

void boat_DISPLAY::drawGnssSection(int y)
    bool fixOk = _hasFix && (millis() - _lastFixMs < FIX_TIMEOUT_MS);

    _canvas.setTextSize(2);
    _canvas.setCursor(6, y);
    _canvas.setTextColor(CYAN, BLACK);
    _canvas.print("GNSS ");
    _canvas.setTextColor(fixOk ? GREEN : RED, BLACK);
    _canvas.print(fixOk ? "FIX OK" : "SEM FIX");

    _canvas.setTextColor(WHITE, BLACK);
    _canvas.setCursor(6, y + 22);
    _canvas.printf("Lat: %.6f", _gnss.latitude);

    _canvas.setCursor(6, y + 44);
    _canvas.printf("Lon: %.6f", _gnss.longitude);

    _canvas.setTextSize(1);
    _canvas.setTextColor(DARKGREY, BLACK);
    _canvas.setCursor(6, y + 66);
    _canvas.printf("Ultima posicao ha %lu s", (unsigned long)((millis() - _lastFixMs) / 1000));
}

void boat_DISPLAY::drawImuSection(int y)
{
    _canvas.setTextSize(2);
    _canvas.setCursor(6, y);
    _canvas.setTextColor(CYAN, BLACK);
    _canvas.print("ACELERACAO");


    float ax = _imu.acceleration.x;
    float ay = _imu.acceleration.y;
    float az = _imu.acceleration.z;

    float mag = sqrtf(ax * ax + ay * ay + az * az);

    _canvas.setTextColor(WHITE, BLACK);
    _canvas.setCursor(6, y + 22);
    _canvas.printf("X:%6.2f Y:%6.2f", ax, ay);
    _canvas.setCursor(6, y + 44);
    _canvas.printf("Z:%6.2f |a|:%5.2f", az, mag);

}


void boat_DISPLAY::drawScreen()
{
    _canvas.fillSprite(BLACK);
    drawHeader("Painel", 0x0010);   
    drawGnssSection(30);
    drawImuSection(108);
    _canvas.pushSprite(0, 0);
}

void boat_DISPLAY::update()
{
    if (millis() - _lastDrawMs >= DRAW_PERIOD_MS)
    {
        _lastDrawMs = millis();
        drawScreen();
    }
}
