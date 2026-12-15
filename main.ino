#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
//OLED
#include <Wire.h>
#include <math.h>
#include <string.h>

const char *ssid = "YOUR_WIFI_NAME";
const char *password = "YOUR_WIFI_PASSWORD";
const char *api_key = "YOUR_API_KEY";

JsonDocument doc;
float temp=0;

String cityName;
unsigned long lastDraw=0;

String weatherMain;
bool isNight = false;

bool hasData = false;
unsigned long lastFetch = 0;

const uint8_t TTP223_PIN = 19;//ttp223

uint8_t  cityIndex = 0;
bool     needFetch = true;
const char *CITIES[] = {
  "q=Singapore,SG",
  "q=Dubai,AE",
  "q=New%20York,US",
  "q=Tehran,IR"
};
const uint8_t CITY_COUNT = sizeof(CITIES) / sizeof(CITIES[0]);

long cityTzOffset = 12600;   

//OLED
const uint8_t OLED_ADDR = 0x3C;

#define OLED_WIDTH   128
#define OLED_HEIGHT  64
#define OLED_OFFSET  2

#define DRAW_BOW 1

//OLED
// =====================================
// Framebuffer
// =====================================

uint8_t framebuffer[8][128];


// =====================================
// Send Command
// =====================================

uint8_t sendCommand(uint8_t cmd)
{
    Wire.beginTransmission(OLED_ADDR);
    Wire.write(0x00);
    Wire.write(cmd);

    return Wire.endTransmission();
}


// =====================================
// Send Display Data
// =====================================

uint8_t sendData(uint8_t data)
{
    Wire.beginTransmission(OLED_ADDR);
    Wire.write(0x40);
    Wire.write(data);

    return Wire.endTransmission();
}


// =====================================
// Select Page
// =====================================

uint8_t setPage(uint8_t page)
{
    if (page > 7)
        return 1;

    return sendCommand(0xB0 | page);
}


// =====================================
// Select Column
// =====================================

uint8_t setColumn(uint8_t column)
{
    if (column > 131)
        return 1;

    uint8_t error;

    error = sendCommand(column & 0x0F);

    if (error != 0)
        return error;

    error = sendCommand(0x10 | (column >> 4));

    return error;
}


// =====================================
// Clear Framebuffer
// =====================================

void clearBuffer()
{
    for (uint8_t page = 0; page < 8; page++)
    {
        for (uint8_t column = 0; column < OLED_WIDTH; column++)
        {
            framebuffer[page][column] = 0x00;
        }
    }
}


// =====================================
// Draw Pixel
// =====================================

void drawPixel(int16_t x, int16_t y, uint8_t color)
{
    if (x < 0 || x >= OLED_WIDTH ||
        y < 0 || y >= OLED_HEIGHT)
        return;

    uint8_t page = y / 8;
    uint8_t bit = y % 8;

    uint8_t mask = 1 << bit;

    if (color)
        framebuffer[page][x] |= mask;
    else
        framebuffer[page][x] &= (uint8_t)~mask;
}


// =====================================
// Draw Line
// =====================================

void drawLine(int16_t x0, int16_t y0,
              int16_t x1, int16_t y1,
              uint8_t color)
{
    int16_t dx = abs(x1 - x0);
    int16_t dy = abs(y1 - y0);

    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;

    int16_t err = dx - dy;

    while (true)
    {
        drawPixel(x0, y0, color);

        if (x0 == x1 && y0 == y1)
            break;

        int16_t e2 = 2 * err;

        if (e2 > -dy)
        {
            err -= dy;
            x0 += sx;
        }

        if (e2 < dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}


// =====================================
// Draw Ring
// =====================================

void drawRing(int16_t cx, int16_t cy,
              int16_t r, int16_t thickness,
              uint8_t color)
{
    int16_t rIn = r - thickness;

    for (int16_t y = -r; y <= r; y++)
    {
        for (int16_t x = -r; x <= r; x++)
        {
            int16_t d = x * x + y * y;

            if (d <= r * r && d > rIn * rIn)
                drawPixel(cx + x, cy + y, color);
        }
    }
}

// =====================================
// Update Display
// =====================================

uint8_t updateDisplay()
{
    uint8_t error;

    for (uint8_t page = 0; page < 8; page++)
    {
        error = setPage(page);

        if (error != 0)
            return error;

        error = setColumn(OLED_OFFSET);

        if (error != 0)
            return error;

        for (uint8_t x = 0; x < OLED_WIDTH; x += 16)
        {
            Wire.beginTransmission(OLED_ADDR);
            Wire.write(0x40);

            for (uint8_t i = 0; i < 16; i++)
                Wire.write(framebuffer[page][x + i]);

            error = Wire.endTransmission();

            if (error != 0)
                return error;
        }
    }

    return 0;
}


// ===== Digit font 5x7 (each byte = one column, bit0 = top) =====
const uint8_t NUM_FONT[42][5] = {
  {0x3E,0x51,0x49,0x45,0x3E}, // 0
  {0x00,0x42,0x7F,0x40,0x00}, // 1
  {0x42,0x61,0x51,0x49,0x46}, // 2
  {0x21,0x41,0x45,0x4B,0x31}, // 3
  {0x18,0x14,0x12,0x7F,0x10}, // 4
  {0x27,0x45,0x45,0x45,0x39}, // 5
  {0x3C,0x4A,0x49,0x49,0x30}, // 6
  {0x01,0x71,0x09,0x05,0x03}, // 7
  {0x36,0x49,0x49,0x49,0x36}, // 8
  {0x06,0x49,0x49,0x29,0x1E}, // 9
  {0x00,0x60,0x60,0x00,0x00}, // .
  {0x08,0x08,0x08,0x08,0x08}, // -
  {0x3E,0x41,0x41,0x41,0x22}, // C
  {0x23,0x13,0x08,0x64,0x62},  // %
  {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36}, // A B
  {0x3E,0x41,0x41,0x41,0x22}, {0x7F,0x41,0x41,0x41,0x3E}, // C D
  {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x09,0x01}, // E F
  {0x3E,0x41,0x41,0x51,0x73}, {0x7F,0x08,0x08,0x08,0x7F}, // G H
  {0x00,0x41,0x7F,0x41,0x00}, {0x20,0x40,0x41,0x3F,0x01}, // I J
  {0x7F,0x08,0x14,0x22,0x41}, {0x7F,0x40,0x40,0x40,0x40}, // K L
  {0x7F,0x02,0x1C,0x02,0x7F}, {0x7F,0x04,0x08,0x10,0x7F}, // M N
  {0x3E,0x41,0x41,0x41,0x3E}, {0x7F,0x09,0x09,0x09,0x06}, // O P
  {0x3E,0x41,0x51,0x21,0x5E}, {0x7F,0x09,0x19,0x29,0x46}, // Q R
  {0x26,0x49,0x49,0x49,0x32}, {0x03,0x01,0x7F,0x01,0x03}, // S T
  {0x3F,0x40,0x40,0x40,0x3F}, {0x1F,0x20,0x40,0x20,0x1F}, // U V
  {0x3F,0x40,0x38,0x40,0x3F}, {0x63,0x14,0x08,0x14,0x63}, // W X
  {0x03,0x04,0x78,0x04,0x03}, {0x61,0x51,0x49,0x45,0x43}, // Y Z
  {0x00,0x00,0x00,0x00,0x00},                             // space 
  {0x00,0x36,0x36,0x00,0x00}                              // : 
};

int8_t fontIndex(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c == '.') return 10;
    if (c == '-') return 11;
    if (c == 'C') return 12;
    if (c == '%') return 13;
    
    if (c >= 'A' && c <= 'Z') return 14 + (c - 'A');
    if (c == ' ') return 40;
    if (c == ':') return 41;
    return -1;
}

void drawNumChar(char c, int16_t x, int16_t y, uint8_t scale)
{
    int8_t idx = fontIndex(c);
    if (idx < 0) return;

    for (uint8_t col = 0; col < 5; col++)
        for (uint8_t row = 0; row < 7; row++)
            if (NUM_FONT[idx][col] & (1 << row))
                for (uint8_t sx = 0; sx < scale; sx++)
                    for (uint8_t sy = 0; sy < scale; sy++)
                        drawPixel(x + col * scale + sx, y + row * scale + sy, 1);
}

int16_t numTextWidth(const char *text, uint8_t scale)
{
    return strlen(text) * 6 * scale - scale;
}

void drawNumText(const char *text, int16_t x, int16_t y, uint8_t scale)
{
    while (*text)
    {
        drawNumChar(*text, x, y, scale);
        x += 6 * scale;
        text++;
    }
}
//ICONS
void fillCircle(int16_t cx, int16_t cy, int16_t r, uint8_t color)
{
    for (int16_t y = -r; y <= r; y++)
        for (int16_t x = -r; x <= r; x++)
            if (sq(x) + sq(y) <= sq(r))
                drawPixel(cx + x, cy + y, color);
}

void drawSun(int16_t cx, int16_t cy)
{
    fillCircle(cx, cy, 5, 1);
    drawLine(cx, cy - 8, cx, cy - 10, 1);
    drawLine(cx, cy + 8, cx, cy + 10, 1);
    drawLine(cx - 8, cy, cx - 10, cy, 1);
    drawLine(cx + 8, cy, cx + 10, cy, 1);
    drawLine(cx - 6, cy - 6, cx - 7, cy - 7, 1);
    drawLine(cx + 6, cy - 6, cx + 7, cy - 7, 1);
    drawLine(cx - 6, cy + 6, cx - 7, cy + 7, 1);
    drawLine(cx + 6, cy + 6, cx + 7, cy + 7, 1);
}

void drawMoon(int16_t cx, int16_t cy)
{
    fillCircle(cx, cy, 8, 1);
    fillCircle(cx + 5, cy - 3, 7, 0);   
    drawPixel(cx + 7, cy - 7, 1);       
    drawPixel(cx + 9, cy + 1, 1);
}

void drawCloud(int16_t cx, int16_t cy)
{
    fillCircle(cx - 5, cy + 1, 4, 1);
    fillCircle(cx + 1, cy - 3, 5, 1);
    fillCircle(cx + 6, cy + 1, 4, 1);
    for (int16_t x = cx - 9; x <= cx + 10; x++)
        for (int16_t y = cy + 2; y <= cy + 5; y++)
            drawPixel(x, y, 1);
}

void drawRain(int16_t cx, int16_t cy)
{
    drawCloud(cx, cy - 4);
    int s = (millis() / 250) % 3;       
    drawLine(cx - 6, cy + 4 + s, cx - 7, cy + 6 + s, 1);
    drawLine(cx,     cy + 5 + s, cx - 1, cy + 7 + s, 1);
    drawLine(cx + 6, cy + 4 + s, cx + 5, cy + 6 + s, 1);
}

void drawWeatherIcon(int16_t cx, int16_t cy)
{
    if (weatherMain == "Clear")
    {
        if (isNight) drawMoon(cx, cy);
        else         drawSun(cx, cy);
    }
    else if (weatherMain == "Rain" || weatherMain == "Drizzle" ||
             weatherMain == "Thunderstorm")
        drawRain(cx, cy);
    else
        drawCloud(cx, cy);             
}
//
/////////////
void showTemperature(float temp)
{
    clearBuffer();

    // clock
    struct tm t;
    if (getLocalTime(&t, 0)) {
        char tbuf[9];
        snprintf(tbuf, sizeof(tbuf), "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
        drawNumText(tbuf, OLED_WIDTH - numTextWidth(tbuf, 1) - 2, 2, 1);
    }

    // city name
    drawNumText(cityName.c_str(), 2, 2, 1);

    // connecting
    if (!hasData) {
        drawNumText("LOADING...", 4, 29, 2);
        updateDisplay();
        return;
    }

    char buf[12];
    snprintf(buf, sizeof(buf), "%.1f", temp);

    uint8_t scale = 2;
    int16_t numW = numTextWidth(buf, scale);
    int16_t x = 4;
    int16_t y = 29;

    drawNumText(buf, x, y, scale);
    x += numW + 4;

    drawRing(x + 3, y + 3, 3, 1, 1);
    x += 7 + 3;

    drawNumChar('C', x, y, scale);

    drawWeatherIcon(100, 36);
    time_t utcNow = time(nullptr);

    if (utcNow > 1700000000 && cityTzOffset != 12600) {
        time_t cityNow = utcNow + cityTzOffset;
        struct tm c;
        gmtime_r(&cityNow, &c);
        char lbuf[16];
        snprintf(lbuf, sizeof(lbuf), "LOCAL %02d:%02d", c.tm_hour, c.tm_min);
        drawNumText(lbuf, 4, 54, 1);
    }
    updateDisplay();
}


bool fetchWeather()
{
    if (WiFi.status() != WL_CONNECTED) {
        WiFi.reconnect();
        return false;
    }

    String url = String("http://api.openweathermap.org/data/2.5/weather?")
             + CITIES[cityIndex]
             + "&appid=" + api_key + "&units=metric";

    HTTPClient http;
    http.setTimeout(3000);
    http.begin(url);
    int code = http.GET();
    Serial.println(HTTPClient::errorToString(code));

    if (code != 200) {
        http.end();
        return false;
    }

    String payload = http.getString();
    http.end();

    if (deserializeJson(doc, payload)) return false;   // trueا

    temp = doc["main"]["temp"];
    cityName = doc["name"].as<String>();
    cityName.toUpperCase();
    weatherMain = doc["weather"][0]["main"].as<String>();
    String iconCode = doc["weather"][0]["icon"].as<String>();
    isNight = iconCode.endsWith("n");

    cityTzOffset = doc["timezone"].as<long>();
    Serial.println(cityTzOffset);

    hasData = true;
    return true;
}

//ttp223
void handleTouch()
{
    // TTP223 default output is HIGH while touched.
    // Detect only the LOW-to-HIGH transition (one event per touch).
    static bool previousTouchState = LOW;

    bool currentTouchState = digitalRead(TTP223_PIN);

    if (currentTouchState == HIGH && previousTouchState == LOW)
    {
        cityIndex = (cityIndex + 1) % CITY_COUNT;
        hasData = false;
        cityName="";
        needFetch = true;

        Serial.print("Touch detected. City: ");
        Serial.println(CITIES[cityIndex]);
    }

    previousTouchState = currentTouchState;
}

void setup() {
    Serial.begin(115200);
    pinMode(TTP223_PIN, INPUT);
    Wire.begin(21, 22);
    Wire.setClock(400000);
    delay(100);

    sendCommand(0xAF);      // Display ON

    clearBuffer();
    showTemperature(0);     //  LOADING

    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\nWiFi connected");

    configTime(12600, 0, "pool.ntp.org", "time.nist.gov");
}


void loop() {
    // reconecting every 10 sec
    unsigned long wait = hasData ? 600000UL : 5000UL;
    handleTouch();

   if (needFetch || millis() - lastFetch >= wait) {
    needFetch = false;
    lastFetch = millis();
    fetchWeather();
    }

    if (millis() - lastDraw >= 200) {
        lastDraw = millis();
        showTemperature(temp);
    }
}
