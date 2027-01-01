#pragma once
// The live page, at http://cleanairclock.local on your home Wi-Fi.
// It uses air, place, dataOk and triedOnce from clean_air_clock.ino.

bool livePageStarted = false;

void loadLocation() {
    Preferences prefs;
    if (!prefs.begin("place", true)) return;  // nothing saved yet, so keep Kolkata
    double lat = prefs.getDouble("lat", NAN);
    double lon = prefs.getDouble("lon", NAN);
    prefs.end();
    if (validLocation(lat, lon)) {
        place.lat = lat;
        place.lon = lon;
    }
}

bool saveLocation(const Location &newPlace) {
    Preferences prefs;
    if (!prefs.begin("place", false)) return false;
    bool ok = prefs.putDouble("lat", newPlace.lat) && prefs.putDouble("lon", newPlace.lon);
    prefs.end();
    return ok;
}

String airHtml() {
    if (!dataOk) {
        return "<div class=\"big grey\"><b>No fresh data</b>Trying again. This page reloads by itself.</div>";
    }

    AirLevel level = classify(air);
    const char *color = "yellow", *title = "About normal";
    if (level == AirLevel::Cleaner) { color = "green"; title = "Cleaner than usual"; }
    if (level == AirLevel::Worse) { color = "red"; title = "Worse than usual"; }

    char text[500];
    snprintf(text, sizeof(text),
             "<div class=\"big %s\"><b>%s</b><span class=\"num\">%.0f</span> &micro;g/m&sup3; PM2.5</div>"
             "<p>24-hour average: <b>%.0f</b> &micro;g/m&sup3;<br>US AQI: <b>%s</b><br>Updated %lu min ago</p>",
             color, title, air.pm25, air.average,
             air.usAqi >= 0 ? String(air.usAqi).c_str() : "not available",
             (unsigned long)((millis() - lastGoodMs) / 60000));
    String html = text;

    if (air.bestStart > 0) {
        char from[32], to[32];
        formatTime(air, air.bestStart, true, from, sizeof(from));
        formatTime(air, air.bestStart + 3 * 3600, false, to, sizeof(to));
        snprintf(text, sizeof(text),
                 "<p>Best time to go out: <b>%s to %s</b>, at about %.0f &micro;g/m&sup3;</p>",
                 from, to, air.bestPm25);
        html += text;
    }
    html += "<small>These are estimates, not a local sensor. Cleaner than usual doesn't mean safe: "
            "the WHO daily guideline is 15 &micro;g/m&sup3;.</small>";
    return html;
}

void handleLive() {
    char where[60];
    snprintf(where, sizeof(where), "<p>Location: <b>%.4f, %.4f</b></p>", place.lat, place.lon);
    sendPage(200, String(where) + airHtml() + R"html(<form method="post" action="/location">
<label for="place">Change location</label><textarea id="place" name="place" rows="4" maxlength="4000" required placeholder="22.5726, 88.3639 or GeoJSON"></textarea>
<button>Save location</button></form>
<script>setInterval(()=>{const p=document.getElementById('place');if(!p.value&&document.activeElement!==p)location.reload()},30000)</script>)html");
}

void handleLocation() {
    Location newPlace;
    if (!parseLocation(server.arg("place").c_str(), newPlace)) {
        sendPage(400, "<p>I couldn't read that location. Use <b>latitude, longitude</b>, such as "
                      "22.5726, 88.3639, or GeoJSON of up to 4000 characters.</p>"
                      "<p><a href=\"/\">Go back</a></p>");
        return;
    }
    if (!saveLocation(newPlace)) {
        sendPage(500, "<p>Could not save the location.</p><p><a href=\"/\">Go back</a></p>");
        return;
    }

    place = newPlace;
    dataOk = false;      // the old numbers belong to the old place
    triedOnce = false;   // so get new ones right away
    Serial.printf("New location: %.4f, %.4f\n", place.lat, place.lon);
    server.sendHeader("Location", "/");
    server.send(303, "text/plain", "");
}

void startLivePage() {
    Serial.printf("Live page: http://%s.local or http://%s\n", HOST_NAME, WiFi.localIP().toString().c_str());
    if (livePageStarted) return;
    if (!MDNS.begin(HOST_NAME)) Serial.println("The .local name is not available, use the IP address");
    server.on("/", HTTP_GET, handleLive);
    server.on("/location", HTTP_POST, handleLocation);
    server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
    server.begin();
    livePageStarted = true;
}

// The setup page uses the same server, so its "/" must not be answered by the live page.
void stopLivePage() {
    if (!livePageStarted) return;
    MDNS.end();
    server.stop();
    server.removeRoute("/", HTTP_GET);
    livePageStarted = false;
}
