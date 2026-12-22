#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

const char *ssid = "************";
const char *password = "************";
const char *api_key = "************";

JsonDocument doc;
float temp=0;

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
      String payload = http.getString();   
      Serial.println(payload);             
      deserializeJson(doc, payload);
      temp=doc["main"]["temp"];
      Serial.println(temp);
      Serial.println(http.getString());
      http.end();
      break;
    }
    http.end();
    delay(2000);
  }
}
void loop() {}
