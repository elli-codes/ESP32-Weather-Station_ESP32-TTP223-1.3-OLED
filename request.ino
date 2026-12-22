#include <WiFi.h>
#include <HTTPClient.h>

const char *ssid = "*****";
const char *password = "******";
const char *api_key = "KEY";

void setup() {
  Serial.begin(115200);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");

  String url = String("http://api.openweathermap.org/data/2.5/weather?q=Tehran,IR&appid=")
               + api_key + "&units=metric";

  for (int i = 1; i <= 5; i++) {
    HTTPClient http;
    http.setTimeout(10000);
    http.begin(url);
    int code = http.GET();
    Serial.println(HTTPClient::errorToString(code));

    if (code == 200) {
      Serial.println(http.getString());
      http.end();
      break;
    }
    http.end();
    delay(2000);
  }
}

void loop() {}
