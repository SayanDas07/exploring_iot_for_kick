#pragma once
// Reads the Open-Meteo reply and decides which LED to light.

#include <cJSON.h>

enum class AirLevel { Cleaner, Normal, Worse };

struct AirData {
    float pm25 = 0;     // current PM2.5, in ug/m3
    float average = 0;  // average PM2.5 over the last 24 hours
    int usAqi = -1;     // -1 means not available
    int hours = 0;      // how many hourly values are in the average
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

// Returns false if the reply is broken or incomplete, and leaves `out` unchanged.
inline bool parseAirData(const char *json, AirData &out) {
    cJSON *root = cJSON_Parse(json);
    if (root == nullptr) return false;

    const cJSON *current = cJSON_GetObjectItemCaseSensitive(root, "current");
    const cJSON *now = cJSON_GetObjectItemCaseSensitive(current, "time");
    const cJSON *pm25 = cJSON_GetObjectItemCaseSensitive(current, "pm2_5");
    const cJSON *aqi = cJSON_GetObjectItemCaseSensitive(current, "us_aqi");
    const cJSON *hourly = cJSON_GetObjectItemCaseSensitive(root, "hourly");
    const cJSON *times = cJSON_GetObjectItemCaseSensitive(hourly, "time");
    const cJSON *values = cJSON_GetObjectItemCaseSensitive(hourly, "pm2_5");

    bool ok = cJSON_IsNumber(now) && cJSON_IsNumber(pm25) &&
              cJSON_IsArray(times) && cJSON_IsArray(values);

    if (ok) {
        // Average only the last 24 hours. Skip future hours and missing values.
        double sum = 0;
        int hours = 0;
        const cJSON *t = times->child;
        const cJSON *v = values->child;
        for (; t != nullptr && v != nullptr; t = t->next, v = v->next) {
            if (!cJSON_IsNumber(t) || !cJSON_IsNumber(v)) continue;
            double age = now->valuedouble - t->valuedouble;
            if (age < 0 || age >= 24 * 3600) continue;
            sum += v->valuedouble;
            hours++;
        }

        ok = hours >= MIN_HOURS && sum > 0;
        if (ok) {
            out.pm25 = pm25->valuedouble;
            out.average = sum / hours;
            out.usAqi = cJSON_IsNumber(aqi) ? aqi->valueint : -1;
            out.hours = hours;
        }
    }

    cJSON_Delete(root);
    return ok;
}
