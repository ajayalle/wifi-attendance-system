# Wi-Fi Attendance System with ESP32

A team Design Engineering prototype for recording consented, registered Wi-Fi device presence and updating subject-wise attendance in Google Sheets.

**Stack:** ESP32-WROOM-32 · Arduino C++ · Wi-Fi AP + STA · Google Apps Script · Google Sheets · 16×2 LCD

## Architecture

```mermaid
flowchart LR
  Devices[Registered student devices] -->|Join hotspot| ESP[ESP32 AP + STA]
  Buttons[Teacher: semester and subject] --> ESP
  ESP --> LCD[16x2 LCD]
  ESP -->|Authenticated HTTPS POST| Script[Apps Script]
  Script --> Sheet[Google Sheets]
```

## Features

- Three semester options and six subject choices per semester (as in the report).
- Tracks MAC addresses of clients actually connected to the ESP32 hotspot, retaining recently seen addresses for five minutes.
- Creates a timestamped session column and records P/A, total present and per-student attendance percentages; percentages at or below 60% are highlighted.
- Teacher edits can recompute percentages. The system continues to update the active session, so a correction during live operation can be overwritten.

## Hardware

ESP32-WROOM-32, 16×2 parallel LCD, six momentary buttons and suitable regulated power. Verify your exact module's power and logic-level requirements. The LCD pin mapping is RS=14, E=27, D4=26, D5=25, D6=33, D7=32; buttons GPIO 23,22,21,19,18,5 use internal pull-ups (switch to GND). GPIO5 is a strapping pin: verify your board's boot behavior before use.

## Setup with synthetic data only

1. Create a private Google Sheet. Create a tab named `5th-vlsi` (other valid names follow the firmware subject arrays). Put headers in row 4: A Serial, B Enrollment, C Name, D MAC, E Attendance %. Add synthetic student records beginning row 5. Keep rows 1–3 for optional title text. Reserve columns F onward for attendance. If a `Total Present:` footer exists, put it in column C below all students; insert new students above the footer.
2. Open Extensions → Apps Script in that spreadsheet. Replace `Code.gs` with the supplied script. In Project Settings → Script Properties, set `SPREADSHEET_ID` to your test spreadsheet's ID and `API_TOKEN` to a randomly generated secret (32+ hex characters). Deploy a web app as the owner, granting only the access necessary for the test ESP32 to reach it. A public endpoint, if required by your account, must never be used without the token. Set the project time zone. Never share the token or actual student data in GitHub. Account policies may restrict web app deployments.
3. Install Arduino IDE with the ESP32 board core and LiquidCrystal library. Copy `firmware/attendance/config.example.h` to `config.h` in the same directory. Fill in your test network credentials, deployment URL, API token, and verified trusted PEM root certificate(s) for both Google script hosts. The firmware uses NTP to establish time for TLS certificate validation. Do not bypass TLS checks.
4. Open `firmware/attendance/attendance.ino`, select the correct ESP32 board and port, compile and flash. Use Serial Monitor at 115200 baud. Select semester and subject with buttons, then connect test devices to the configured hotspot. Register their observed Wi-Fi MACs only with permission. A fresh boot/selection starts a new session.
5. Confirm the P/A values, footer and percentages on the sheet. Test disconnected clients after the five-minute window, empty client lists and manual edits. Stop the ESP32 before making final attendance corrections.

## Local check

```bash
node tests/test_helpers.js
```

Seven helper assertions passed using Node. Full Apps Script integration, ESP32 firmware compilation, TLS/certificate chain, cloud deployment, LCD and hardware tests remain unverified. This is a reconstructed prototype, not a production attendance solution.

## Security, privacy and limitations

- Real Wi-Fi credentials, endpoint and student information from the report have been excluded. Rotate any credentials exposed in previously distributed reports and revoke old deployments if appropriate.
- Added token-authenticated POST for both session reset and attendance, TLS verification, restricted subject names, script lock, MAC normalization and exclusion of footer from student calculations. The original GET reset and public count lookup are no longer provided. Inactive MAC entries are removed and empty lists are sent. Percentages count only P/A entries, ignoring blanks. No personal MAC data is printed to serial.
- MAC addresses are personal device identifiers and do not prove a student's identity or physical presence. Randomization, spoofing, connection limits, shared devices, disconnections and Wi-Fi/cloud outages can cause errors. Obtain consent, restrict spreadsheet access and minimize retention. The report's 90-student goal is not a verified capacity measurement; the extracted code is for one ESP32. Multiple ESP32 devices would require server-side aggregation/session coordination to prevent overwriting one another.
- The firmware waits for Wi-Fi in setup; retry/reconnection and cloud integration should be tested. Rate limits and session restart behavior require evaluation before real use.

See [attribution](docs/ATTRIBUTION.md).
