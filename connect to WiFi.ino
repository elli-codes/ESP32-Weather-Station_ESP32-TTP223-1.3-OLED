#include <WiFi.h>

		const  char *ssid="*********";
		const  char *password="*********";

		void setup() {
		  Serial.begin(115200);
 		 Serial.println();

  		///wifi
  		WiFi.begin(ssid,password);
   Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("✅ WiFi connected");
  Serial.print("📶 Static IP: ");
  Serial.println(WiFi.localIP());
}

void loop() { }
