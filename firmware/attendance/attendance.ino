#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <LiquidCrystal.h>
#include "esp_wifi.h"
#include <map>

std::map<String, unsigned long> lastSeen; // MAC → last seen time
const unsigned long attendanceTimeout = 5 * 60 * 1000; // 5 minutes in ms

LiquidCrystal lcd(14,27,26,25,33,32);

#include "config.h"
#include <time.h>

// Flag to send restart signal only once
bool firstRun = true;

// Pins for semester and subject buttons
const int semButtons[3] = {23, 22, 21}; // 3rd, 5th, 7th
const int subjectButtons[6] = {23, 22, 21, 19, 18, 5};

// Subject lists for each semester
String subjects_3rd[6] = {"acd", "cs", "em", "na", "maths3", "dcom"};
String subjects_5th[6] = {"vlsi", "pe", "pom", "pp", "adc", "ipdc"};
String subjects_7th[6] = {"tt", "pcb", "veri", "ai", "ml", "iot"};

String selectedSem = "";
String currentSubject = "";


void sendRestartSignal(String subjectName);
void sendToGoogle(String jsonData, String sheetname);

void setup() {
  Serial.begin(115200);
   // Initialize buttons
  for (int i = 0; i < 3; i++) pinMode(semButtons[i], INPUT_PULLUP);


    for (int i = 0; i < 6; i++) pinMode(subjectButtons[i], INPUT_PULLUP);




    // Connect ESP32 to main Wi-Fi
    WiFi.mode(WIFI_AP_STA); // Station + AP mode
    WiFi.begin(mainSSID, mainPassword);
    Serial.print("Connecting to main Wi-Fi...");
    while (WiFi.status() != WL_CONNECTED) {
      delay(1000);
      Serial.print(".");
    }
    Serial.println("\nConnected to main Wi-Fi!");
    configTime(0, 0, "pool.ntp.org", "time.google.com");

    // Create student Wi-Fi AP
    bool apStatus = WiFi.softAP(studentSSID, studentPassword);
    if (apStatus) {
      Serial.println("Student Wi-Fi AP created successfully!");
    } else {
      Serial.println("Failed to create student Wi-Fi AP!");
    }

    delay(2000); // Short delay for AP to initialize

    lcd.begin(16,2);
    lcd.setCursor(0,0);
    lcd.print ("Select Semester:");
    lcd.setCursor(0,1);
    lcd.print ("1.3rd 2.5th 3.7t");
}

void loop() {
  // Subject selection (same as before)
   if (selectedSem == "") {
    for (int i = 0; i < 3; i++) {
      if (digitalRead(semButtons[i]) == LOW) {
        if (i == 0) selectedSem = "3rd";
        else if (i == 1) selectedSem = "5th";
        else if (i == 2) selectedSem = "7th";
        Serial.println("Semester selected: " + selectedSem);
        lcd.clear();
        lcd.print("Selected Sem: ");
        lcd.setCursor(0,1);
        lcd.print(selectedSem);
        delay(1500);
        lcd.clear();
        lcd.print("Select Subject");
        delay(2000);
        break;


   }
 }
 delay(200);
 return;
}
if(selectedSem == "3rd"){
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print ("1.ACD 2.CS 3.EM");
  lcd.setCursor(0,1);
  lcd.print ("4.NA 5.M3 6.DC");
} else if (selectedSem == "5th") {
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print ("1.VLSI 2.PE 3POM");
  lcd.setCursor(0,1);
  lcd.print ("4.PP 5.ADC 6IPDC");
} else if (selectedSem == "7th") {
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print ("1.TT 2.PCB 3VERI");
  lcd.setCursor(0,1);
  lcd.print ("4.AI 5.ML 6IOT");
}
if (currentSubject == "") {
  for (int i = 0; i < 6; i++) {
    if (digitalRead(subjectButtons[i]) == LOW) {
      if (selectedSem == "3rd") currentSubject = subjects_3rd[i];
      else if (selectedSem == "5th") currentSubject = subjects_5th[i];
      else if (selectedSem == "7th") currentSubject = subjects_7th[i];
      Serial.println("Subject selected: " + currentSubject);
      delay(500);
      // Send restart signal to Google Sheet
      sendRestartSignal(selectedSem + "-" + currentSubject);
      break;
    }
  }
  delay(200);
  return;
}

lcd.clear();
lcd.setCursor(0, 0);
lcd.print(selectedSem);
lcd.setCursor(0, 1);
lcd.print(currentSubject);

// Get current connected devices
wifi_sta_list_t stationList;


    if (esp_wifi_ap_get_sta_list(&stationList) != ESP_OK) { delay(1000); return; }

    // Record MACs + update last seen time
    unsigned long now = millis();
    for (int i = 0; i < stationList.num; i++) {
      wifi_sta_info_t station = stationList.sta[i];
      char macStr[18];
      snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X",
               station.mac[0], station.mac[1], station.mac[2],
               station.mac[3], station.mac[4], station.mac[5]);
      lastSeen[String(macStr)] = now; // update time
    }

    // Drop expired entries to bound memory usage.
    for (auto it = lastSeen.begin(); it != lastSeen.end();) {
      if (now - it->second > attendanceTimeout) it = lastSeen.erase(it);
      else ++it;
    }

    // Prepare list of active (recently seen) MACs
    String json = "{\"token\":\"" + String(apiToken) + "\",\"macs\":[";
    bool first = true;
    for (auto const &entry : lastSeen) {
      if (now - entry.second <= attendanceTimeout) { // seen within 5 min
        if (!first) json += ",";
        json += "\"" + entry.first + "\"";
        first = false;
      }
    }
    json += "]}";

    // Send even an empty list so stale attendance is updated.
    if (firstRun) sendRestartSignal(selectedSem + "-" + currentSubject);
    if (!firstRun) sendToGoogle(json, selectedSem + "-" + currentSubject);
    delay(5000);
}

// Google Apps Script ContentService may redirect to googleusercontent.com.
// Follow the redirect with GET, not a repeated POST.
String postRequest(const String& payload, const String& sheetname) {
  if (WiFi.status() != WL_CONNECTED || time(nullptr) < 1700000000) return "";
  WiFiClientSecure client;
  client.setCACert(rootCA);
  HTTPClient http;
  String url = String(scriptURL) + "?subject=" + sheetname;
  if (!http.begin(client, url)) return "";
  const char* headers[] = {"Location"};
  http.collectHeaders(headers, 1);
  http.addHeader("Content-Type", "application/json");
  int status = http.POST(payload);
  String response = "";
  if (status == 200) response = http.getString();
  else if (status == 302 || status == 303) {
    String redirect = http.header("Location");
    http.end();
    if (!redirect.startsWith("https://script.googleusercontent.com/")) return "";
    WiFiClientSecure redirectClient;
    redirectClient.setCACert(rootCA);
    HTTPClient follow;
    if (follow.begin(redirectClient, redirect)) {
      if (follow.GET() == 200) response = follow.getString();
      follow.end();
    }
    return response;
  }
  http.end();
  return response;
}

void sendToGoogle(String jsonData, String sheetname) {
  String response = postRequest(jsonData, sheetname);
  Serial.println(response.startsWith("OK:") ? "Attendance updated" : "Attendance update not confirmed");
}

void sendRestartSignal(String subjectName) {
  if (!firstRun || subjectName == "") return;
  String payload = "{\"token\":\"" + String(apiToken) + "\",\"restart\":true}";
  if (postRequest(payload, subjectName) == "OK:restart") firstRun = false;
}
