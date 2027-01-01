#pragma once
// Wi-Fi setup page. The ESP32 creates its own Wi-Fi network, and you enter your
// home Wi-Fi details on a web page. They are saved in flash, so they survive a restart.

#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

constexpr char SETUP_SSID[] = "CleanAirClock-Setup";
constexpr char SETUP_PASSWORD[] = "cleanair123";  // at least 8 characters
constexpr char HOST_NAME[] = "cleanairclock";  // http://cleanairclock.local
constexpr uint32_t SETUP_TIMEOUT_MS = 5UL * 60UL * 1000UL;

WebServer server(80);
DNSServer dns;
String networkOptions;
String savedSsid;
String savedPassword;
uint32_t setupStartMs = 0;

// Network names come from other people's routers, so never put them in HTML as they are.
String htmlEscape(const String &text) {
    String out;
    for (size_t i = 0; i < text.length(); i++) {
        char c = text[i];
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else if (c == '"') out += "&quot;";
        else if (c == '\'') out += "&#39;";
        else out += c;
    }
    return out;
}

// Wi-Fi rules: name 1-32 bytes, password 8-63, or empty for an open network.
bool validCredentials(const String &ssid, const String &password) {
    if (ssid.length() < 1 || ssid.length() > 32) return false;
    return password.length() == 0 || (password.length() >= 8 && password.length() <= 63);
}

bool loadCredentials() {
    Preferences prefs;
    if (!prefs.begin("wifi", true)) return false;  // nothing saved yet
    savedSsid = prefs.getString("ssid", "");
    savedPassword = prefs.getString("password", "");
    prefs.end();
    return savedSsid.length() > 0;
}

bool saveCredentials(const String &ssid, const String &password) {
    Preferences prefs;
    if (!prefs.begin("wifi", false)) return false;
    prefs.putString("ssid", ssid);
    prefs.putString("password", password);
    bool ok = prefs.getString("ssid", "") == ssid && prefs.getString("password", "") == password;
    prefs.end();
    return ok;
}

constexpr char PAGE_START[] = R"html(<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Clean Air Clock</title>
<style>body{font:17px/1.5 system-ui,sans-serif;max-width:420px;margin:0 auto;padding:24px;background:#fff;color:#1d2433}
h1{margin-bottom:8px}label{display:block;margin-top:18px;font-weight:600}input,textarea,button{box-sizing:border-box;width:100%;font:inherit;padding:12px;margin-top:6px;border:1px solid #8a93a3;border-radius:8px}
button{margin-top:26px;background:#17722f;border:0;color:#fff;font-weight:600}
.big{border-radius:12px;padding:16px 20px;margin:16px 0}.big b{display:block;font-size:26px;line-height:1.25}.num{font-size:44px;font-weight:700;line-height:1.1}
.green{background:#17722f;color:#fff}.yellow{background:#ffd23c}.red{background:#b3261e;color:#fff}.grey{background:#dfe3ea}small{color:#525c6d}</style></head><body><h1>Clean Air Clock</h1>)html";

void sendPage(int status, const String &body) {
    server.send(status, "text/html; charset=utf-8", String(PAGE_START) + body + "</body></html>");
}

void handleForm() {
    sendPage(200, String(R"html(<p>Choose your home Wi-Fi. It must be a 2.4 GHz network.</p>
<form method="post" action="/save">
<label for="ssid">Wi-Fi name</label><input id="ssid" name="ssid" list="nets" maxlength="32" required autocapitalize="none" autocomplete="off">
<datalist id="nets">)html") + networkOptions + R"html(</datalist>
<label for="password">Password</label><input id="password" name="password" type="password" maxlength="63" autocomplete="off">
<button>Save and connect</button></form>)html");
}

void handleSave() {
    String ssid = server.arg("ssid");
    String password = server.arg("password");

    if (!validCredentials(ssid, password)) {
        sendPage(400, "<p>The name can't be empty, and the password needs 8 to 63 characters.</p>"
                      "<p><a href=\"/\">Try again</a></p>");
        return;
    }
    if (!saveCredentials(ssid, password)) {
        sendPage(500, "<p>Could not save the details.</p><p><a href=\"/\">Try again</a></p>");
        return;
    }

    sendPage(200, "<p>Saved. Connecting to <b>" + htmlEscape(ssid) + "</b>.</p>"
                  "<p>One LED stays on when it works. Then go back to your home Wi-Fi and open "
                  "<b>http://cleanairclock.local</b></p><p>If the yellow LED blinks again after "
                  "about a minute, join the setup Wi-Fi and check the password.</p>");
    Serial.println("Wi-Fi details saved, restarting");
    delay(1500);  // let the page reach the phone first
    ESP.restart();
}

void startSetup() {
    WiFi.disconnect();
    WiFi.mode(WIFI_STA);
    Serial.println("Looking for networks...");
    int found = WiFi.scanNetworks();
    networkOptions = "";
    for (int i = 0; i < found && i < 20; i++) {
        if (WiFi.SSID(i).length() == 0) continue;
        networkOptions += "<option value=\"" + htmlEscape(WiFi.SSID(i)) + "\">";
    }
    WiFi.scanDelete();

    WiFi.mode(WIFI_AP);
    if (!WiFi.softAP(SETUP_SSID, SETUP_PASSWORD)) Serial.println("Could not start the setup Wi-Fi");
    dns.start(53, "*", WiFi.softAPIP());  // opens the page automatically on most phones

    server.on("/", HTTP_GET, handleForm);
    server.on("/save", HTTP_POST, handleSave);
    server.onNotFound([]() {
        server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
        server.send(302, "text/plain", "");
    });
    server.begin();
    setupStartMs = millis();

    Serial.printf("SETUP: join Wi-Fi \"%s\" (password: %s)\n", SETUP_SSID, SETUP_PASSWORD);
    Serial.printf("SETUP: then open http://%s\n", WiFi.softAPIP().toString().c_str());
}

void runSetup() {
    dns.processNextRequest();
    server.handleClient();

    // After a power cut the router may start slower than the ESP32, so try the saved Wi-Fi again.
    if (WiFi.softAPgetStationNum() > 0) setupStartMs = millis();
    if (savedSsid.length() > 0 && millis() - setupStartMs > SETUP_TIMEOUT_MS) ESP.restart();
}
