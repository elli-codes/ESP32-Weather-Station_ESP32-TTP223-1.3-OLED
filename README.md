# ESP32-Weather-Station_ESP32-TTP223-1.3-OLED
A tiny weather station built with an ESP32 and a 1.3" OLED. It shows the live temperature, a weather icon, a clock with seconds, and lets you switch cities with a touch sensor.
The OLED driver, the font and the icons are written from scratch. No display library is needed.

🖥️📽️ YouTube Tutorial Video Link: https://youtu.be/XKwrIz_XILM?si=xZGKE-chsmyKI70j

Features

Live temperature and city name from OpenWeatherMap
Weather icons: sun, moon (clear night), cloud and animated rain
Real-time clock with seconds (NTP)
Touch a sensor to switch between cities
Local time of the selected city
Automatic retry when the network is unstable
OLED driver (SH1106), 5x7 font and icons written from scratch

What you will learn

How to connect an ESP32 to WiFi
How an HTTP request works and what status codes mean
How to read JSON with ArduinoJson
How an OLED works: framebuffer, pages and columns
How to get the exact time with NTP
How to draw icons with simple shapes
How to read a capacitive touch sensor (TTP223)


Hardware

Part	Notes
ESP32 DevKit	Any ESP32 board works
1.3" OLED, 128x64, I2C	SH1106 driver, address 0x3C
TTP223 touch module	Output goes HIGH while touched (default mode)
Breadboard and jumper wires	

Wiring

Both modules are powered from 3.3V.


Module pin	ESP32 pin
OLED VCC	3.3V
OLED GND	GND
OLED SDA	GPIO 21
OLED SCL	GPIO 22
TTP223 VCC	3.3V
TTP223 GND	GND
TTP223 OUT	GPIO 19

I2C needs only two wires: SDA (data) and SCL (clock).



Software requirements

Arduino IDE (tested with 2.3.7)
ESP32 board package from Espressif (board: ESP32 Dev Module)
ArduinoJson version 7 (Sketch > Include Library > Manage Libraries, search ArduinoJson)

WiFi, HTTPClient and Wire are included with the ESP32 board package.



Quick start

Get a free API key. Create an account on openweathermap.org, open My API keys and copy your key. A new key can take a while to activate.

Download this repository and open esp32_weather_station/esp32_weather_station.ino. The folder name and the .ino file name must match.

Edit the settings at the top of the sketch:

const char *ssid = "YOUR_WIFI_NAME";
const char *password = "YOUR_WIFI_PASSWORD";
const char *api_key = "YOUR_API_KEY";
Set your time zone (see Configuration).

Select the board ESP32 Dev Module, choose the port and click Upload.

Open the Serial Monitor at 115200 baud to see what is happening.


The ESP32 supports 2.4 GHz WiFi only.



Configuration

What	Where	Example
WiFi name and password	ssid, password	"MyWiFi"
API key	api_key	"abc123..."
Cities	CITIES[]	"q=London,GB"
Time zone	configTime(12600, ...)	UTC+1 = 3600
Refresh time	wait in loop()	600000UL = 10 minutes

Cities

Each city is the query part of the API URL:


const char *CITIES[] = {
  "q=Singapore,SG",     // City,CountryCode
  "q=Dubai,AE",
  "q=New%20York,US",    // a space becomes %20
  "q=Tehran,IR"
};

You can also use coordinates: "lat=35.69&lon=51.39". Touch the sensor to go to the next city in the list.


Time zone

The offset is in seconds: hours x 3600. Iran is UTC+3:30, so 3.5 x 3600 = 12600. The number 12600 appears in three places in the sketch. Replace all three with your own offset:


long cityTzOffset = 12600;
configTime(12600, 0, ...)
if (... && cityTzOffset != 12600) (this hides the LOCAL line when the city has the same time as you)


How it works

1. Connect to WiFi

WiFi.begin(ssid, password);
while (WiFi.status() != WL_CONNECTED) {
  delay(500);
}

WiFi.begin() starts the connection. The loop waits until the status is WL_CONNECTED.


2. Send an HTTP request

HTTP is how two devices talk over the internet. The ESP32 sends a GET request and the server answers with a status code and some data.


http://api.openweathermap.org/data/2.5/weather?q=Tehran,IR&appid=YOUR_KEY&units=metric

Part	Meaning
api.openweathermap.org/data/2.5/weather	The server and the endpoint
q=Tehran,IR	City and country code
appid=YOUR_KEY	Your API key
units=metric	Degrees Celsius

Status code	Meaning
200	Success
401	Wrong or not-yet-active API key
404	City not found
429	Too many requests
-1	Connection failed (network blocked or unstable)

Read the answer only once. getString() empties the connection, so save the text in a variable:


String payload = http.getString();
http.end();

If a request fails, the sketch simply tries again after 5 seconds. After a success it asks only once every 10 minutes.


The sketch uses plain HTTP to keep the code simple. It only fetches public weather data, but your API key is sent without encryption, so use a free key that you can replace. For private data always use HTTPS.


3. Pick the data with ArduinoJson

The server answers with JSON, which is text made of keys and values (shortened):


{
  "weather": [ { "main": "Clear", "icon": "01n" } ],
  "main": { "temp": 3.7, "humidity": 60 },
  "name": "Tabriz",
  "timezone": 12600
}

ArduinoJson lets us ask directly for the values we want:


JsonDocument doc;
deserializeJson(doc, payload);

float temp         = doc["main"]["temp"];
String cityName    = doc["name"].as<String>();
String weatherMain = doc["weather"][0]["main"].as<String>();
String iconCode    = doc["weather"][0]["icon"].as<String>();
long cityTzOffset  = doc["timezone"].as<long>();

weather[0] is the first item of the list. An icon code that ends with d means day and n means night. timezone is the offset of the city from UTC in seconds.


4. Draw on the OLED

We never draw directly on the screen. We draw into a framebuffer (a block of memory), then send the whole buffer to the OLED:


clearBuffer();                        // wipe the memory
drawNumText(buf, 4, 29, 2);           // draw into the memory
updateDisplay();                      // send it to the screen

Always draw before updateDisplay(). Anything drawn after it is not shown, and the next clearBuffer() erases it.


How the memory is organized:


The screen is 128 x 64 pixels = 8 pages of 128 columns.
One byte holds 8 pixels in a vertical line (bit 0 is the top pixel).
The SH1106 has 132 internal columns, so we start at column 2 (OLED_OFFSET). For an SSD1306 screen set OLED_OFFSET to 0 (not tested).

The driver talks to the display with two kinds of messages. A control byte 0x00 means command and 0x40 means data.


The font is 5x7 pixels. Every byte is one column of a letter and bit 0 is the top row. scale makes each pixel bigger. The font contains 0-9, A-Z, space and . - % :. It has capital letters only, so the city name is converted with toUpperCase().


5. Real-time clock with NTP

NTP (Network Time Protocol) lets the ESP32 ask internet servers for the exact time. The servers give UTC and we add our time zone:


configTime(12600, 0, "pool.ntp.org", "time.nist.gov");

struct tm t;
if (getLocalTime(&t, 0)) {
  // t.tm_hour, t.tm_min, t.tm_sec
}

getLocalTime() returns false until the time is synchronized, so the clock simply does not appear for the first moments. The screen is redrawn every 200 ms, which keeps the seconds moving.


6. Weather icons

Icons are just simple shapes:


Icon	How it is drawn
Sun	Filled circle + 8 short lines
Moon	Big circle minus a smaller circle (color 0 erases pixels)
Cloud	3 circles + a rectangle
Rain	Cloud + 3 lines that move with millis()

Weather (main)	Icon
Clear (day)	Sun
Clear (night)	Moon
Rain, Drizzle, Thunderstorm	Rain
Everything else (Clouds, Snow, Mist, Fog, Haze, ...)	Cloud

7. Switch cities with the touch sensor

The TTP223 output goes HIGH while you touch it. We detect only the change from LOW to HIGH, so one touch means exactly one city change:


if (currentTouchState == HIGH && previousTouchState == LOW) {
  cityIndex = (cityIndex + 1) % CITY_COUNT;
  hasData = false;
  needFetch = true;
}

needFetch makes the sketch request the new city immediately.


8. Local time of the selected city

The timezone value from the server is the city's offset from UTC in seconds, so:


city time = UTC now + timezone

time_t cityNow = time(nullptr) + cityTzOffset;
struct tm c;
gmtime_r(&cityNow, &c);   // seconds -> hours and minutes

The main loop

void loop() {
  handleTouch();                      // 1. check the touch sensor
  // 2. fetch new weather if needed (after a touch, on retry, or every 10 minutes)
  // 3. redraw the screen every 200 ms
}


Troubleshooting

Open the Serial Monitor at 115200 baud first. It prints the result of every request.


Problem	Fix
Stuck on LOADING...	The request is failing. Check the Serial Monitor: -1 means connection failed (retry runs every 5 seconds), 401 wrong key, 404 wrong city name
connection refused sometimes	The network is unstable or blocks the server. Wait for the automatic retry
OLED stays blank	Check SDA = GPIO 21, SCL = GPIO 22, address 0x3C. Run an I2C scanner sketch
Some letters of the city are missing	The font supports A-Z, 0-9, space and . - % : only
The clock does not appear	NTP is not synchronized yet. Wait, or try another time server
The clock shows the wrong time	Check the time zone offset (3 places, see Configuration)
Touch does nothing	Check wiring (OUT to GPIO 19). Some TTP223 boards have jumpers that change the output mode
Icon is always a cloud	Only Clear, Rain, Drizzle and Thunderstorm have their own icon. Print weatherMain to the Serial Monitor to see what the server sent
'JsonDocument' does not name a type	Install ArduinoJson version 7


Security

Never commit your real WiFi password or API key. Keep placeholders in the sketch before you push.
If a key was ever published, create a new one on the OpenWeatherMap website.


Ideas for next steps

Show humidity in the free space at the bottom of the screen
Add icons for snow and fog
Show a different face or message when it is very hot or very cold
Use a battery and a 3D-printed or cardboard case
Move the credentials into a separate secrets.h file that is listed in .gitignore


Credits

Weather data: OpenWeatherMap
JSON parsing: ArduinoJson by Benoit Blanchon

License

MIT License. See the LICENSE file.
