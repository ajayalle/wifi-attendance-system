#pragma once
// Copy to config.h. Never commit your real credentials.
const char* mainSSID = "YOUR_WIFI_SSID";
const char* mainPassword = "YOUR_WIFI_PASSWORD";
const char* studentSSID = "Attendance_Demo";
const char* studentPassword = "CHANGE_THIS_PASSWORD";
const char* scriptURL = "https://script.google.com/macros/s/YOUR_DEPLOYMENT_ID/exec";
// Generate a random token of at least 32 hex characters; set the same token in Script Properties.
const char* apiToken = "YOUR_RANDOM_HEX_TOKEN";
// Trusted PEM root(s) for script.google.com and script.googleusercontent.com.
// Obtain from a trusted CA source; never disable TLS verification.
const char* rootCA = R"PEM(
-----BEGIN CERTIFICATE-----
REPLACE_WITH_TRUSTED_ROOT_CERTIFICATE
-----END CERTIFICATE-----
)PEM";
