#pragma once
// Reads the Open-Meteo reply and decides which LED to light.

#include <cJSON.h>
#include <stdio.h>

enum class AirLevel { Cleaner, Normal, Worse };

struct AirData {
    float pm25 = 0;     // current PM2.5, in ug/m3
    float average = 0;  // average PM2.5 over the last 24 hours
    int usAqi = -1;     // -1 means not available
    int hours = 0;      // how many hourly values are in the average
    long long now = 0;  // time of the reading, in seconds since 1970 (UTC)
    long utcOffset = 0; // local time difference from UTC, in seconds
    long long bestStart = 0;  // start of the cleanest 3 hours ahead, 0 if unknown
    float bestPm25 = 0;       // average PM2.5 in those 3 hours
};

constexpr int MIN_HOURS = 12;           // too few hours gives a poor average
constexpr float CLEANER_BELOW = 0.80f;  // 20% below average
constexpr float WORSE_ABOVE = 1.20f;    // 20% above average

inline AirLevel classify(const AirData &air) {
    if (air.pm25 < air.average * CLEANER_BELOW) return AirLevel::Cleaner;
    if (air.pm25 > air.average * WORSE_ABOVE) return AirLevel::Worse;
    return AirLevel::Normal;
}

inline const char *levelName(AirLevel level) {
    switch (level) {
        case AirLevel::Cleaner: return "GREEN (cleaner than usual)";
        case AirLevel::Worse:   return "RED (worse than usual)";
        default:                return "YELLOW (about normal)";
    }
}

// Writes a local time such as "today, 3 pm" or "tomorrow, 11 am".
inline void formatTime(const AirData &air, long long when, bool withDay, char *out, size_t size) {
    long long local = when + air.utcOffset;
    int minutes = (local % 86400) / 60;
    int hour = minutes / 60, minute = minutes % 60;
    const char *day = "";
    if (withDay) day = local / 86400 == (air.now + air.utcOffset) / 86400 ? "today, " : "tomorrow, ";
    char mins[8] = "";
    if (minute) snprintf(mins, sizeof(mins), ":%02d", minute);
    snprintf(out, size, "%s%d%s %s", day, hour % 12 ? hour % 12 : 12, mins, hour < 12 ? "am" : "pm");
}

// Returns false if the reply is broken or incomplete, and leaves `out` unchanged.
inline bool parseAirData(const char *json, AirData &out) {
    cJSON *root = cJSON_Parse(json);
    if (root == nullptr) return false;

    const cJSON *current = cJSON_GetObjectItemCaseSensitive(root, "current");
    const cJSON *now = cJSON_GetObjectItemCaseSensitive(current, "time");
    const cJSON *pm25 = cJSON_GetObjectItemCaseSensitive(current, "pm2_5");
    const cJSON *aqi = cJSON_GetObjectItemCaseSensitive(current, "us_aqi");
    const cJSON *offset = cJSON_GetObjectItemCaseSensitive(root, "utc_offset_seconds");
    const cJSON *hourly = cJSON_GetObjectItemCaseSensitive(root, "hourly");
    const cJSON *times = cJSON_GetObjectItemCaseSensitive(hourly, "time");
    const cJSON *values = cJSON_GetObjectItemCaseSensitive(hourly, "pm2_5");

    bool ok = cJSON_IsNumber(now) && cJSON_IsNumber(pm25) &&
              cJSON_IsArray(times) && cJSON_IsArray(values);

    if (ok) {
        // Average the last 24 hours, and look for the cleanest 3 hours in a row ahead.
        double sum = 0;
        int hours = 0;
        double a = 0, b = 0;  // the two values before this one
        int inRow = 0;
        double best = 0;
        long long bestStart = 0;
        const cJSON *t = times->child;
        const cJSON *v = values->child;
        for (; t != nullptr && v != nullptr; t = t->next, v = v->next) {
            if (!cJSON_IsNumber(t) || !cJSON_IsNumber(v)) {
                inRow = 0;
                continue;
            }
            double age = now->valuedouble - t->valuedouble;
            if (age >= 0 && age < 24 * 3600) {
                sum += v->valuedouble;
                hours++;
            }
            if (age < 3600) {  // this hour or later
                inRow++;
                double average = (a + b + v->valuedouble) / 3;
                if (inRow >= 3 && (bestStart == 0 || average < best)) {
                    best = average;
                    bestStart = (long long)t->valuedouble - 2 * 3600;
                }
                a = b;
                b = v->valuedouble;
            }
        }

        ok = hours >= MIN_HOURS && sum > 0;
        if (ok) {
            out.pm25 = pm25->valuedouble;
            out.average = sum / hours;
            out.usAqi = cJSON_IsNumber(aqi) ? aqi->valueint : -1;
            out.hours = hours;
            out.now = (long long)now->valuedouble;
            out.utcOffset = cJSON_IsNumber(offset) ? (long)offset->valuedouble : 0;
            out.bestStart = bestStart;
            out.bestPm25 = best;
        }
    }

    cJSON_Delete(root);
    return ok;
}
