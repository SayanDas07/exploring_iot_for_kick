#pragma once
// Turns what you type into a latitude and longitude.
// Accepts "22.5726, 88.3639" or GeoJSON (a point, a line, an area, or a Feature holding one).

#include <cJSON.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct Location {
    double lat = 22.5726;  // Kolkata
    double lon = 88.3639;
};

constexpr size_t MAX_LOCATION_TEXT = 4000;  // the ESP32 has little memory
constexpr int MAX_JSON_DEPTH = 16;

inline bool validLocation(double lat, double lon) {
    return isfinite(lat) && isfinite(lon) && fabs(lat) <= 90 && fabs(lon) <= 180;
}

// Very deep nesting could use up the ESP32's stack, so refuse it before parsing.
inline bool tooDeep(const char *text) {
    int depth = 0;
    for (; *text; text++) {
        if (*text == '[' || *text == '{') depth++;
        if (*text == ']' || *text == '}') depth--;
        if (depth > MAX_JSON_DEPTH) return true;
    }
    return false;
}

// Reads one GeoJSON position. Note the order: [longitude, latitude].
inline bool readPosition(const cJSON *item, double &lon, double &lat) {
    const cJSON *x = cJSON_GetArrayItem(item, 0);
    const cJSON *y = cJSON_GetArrayItem(item, 1);
    if (!cJSON_IsArray(item) || !cJSON_IsNumber(x) || !cJSON_IsNumber(y)) return false;
    lon = x->valuedouble;
    lat = y->valuedouble;
    return validLocation(lat, lon);
}

// Center of a list of positions. For an area, it is the center of the shape itself,
// so a side drawn with many points doesn't pull the center towards it.
inline bool centerOf(const cJSON *positions, bool isArea, Location &out) {
    if (!cJSON_IsArray(positions) || positions->child == nullptr) return false;

    double lon0, lat0;
    if (!readPosition(positions->child, lon0, lat0)) return false;

    double sumX = 0, sumY = 0, area = 0, areaX = 0, areaY = 0, lastX = 0, lastY = 0;
    int count = 0;
    for (const cJSON *p = positions->child; p != nullptr; p = p->next) {
        double lon, lat;
        if (!readPosition(p, lon, lat)) return false;
        double x = lon - lon0, y = lat - lat0;
        double cross = lastX * y - x * lastY;
        area += cross;
        areaX += (lastX + x) * cross;
        areaY += (lastY + y) * cross;
        sumX += x;
        sumY += y;
        lastX = x;
        lastY = y;
        count++;
    }

    bool useArea = isArea && fabs(area) > 1e-12;
    out.lon = lon0 + (useArea ? areaX / (3 * area) : sumX / count);
    out.lat = lat0 + (useArea ? areaY / (3 * area) : sumY / count);
    return validLocation(out.lat, out.lon);
}

// If there are several shapes, the first one is used.
inline bool readGeoJson(const cJSON *item, Location &out) {
    const cJSON *typeItem = cJSON_GetObjectItemCaseSensitive(item, "type");
    if (!cJSON_IsString(typeItem)) return false;
    const char *type = typeItem->valuestring;

    if (!strcmp(type, "FeatureCollection"))
        return readGeoJson(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(item, "features"), 0), out);
    if (!strcmp(type, "Feature"))
        return readGeoJson(cJSON_GetObjectItemCaseSensitive(item, "geometry"), out);
    if (!strcmp(type, "GeometryCollection"))
        return readGeoJson(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(item, "geometries"), 0), out);

    const cJSON *coords = cJSON_GetObjectItemCaseSensitive(item, "coordinates");
    if (!strcmp(type, "Point")) return readPosition(coords, out.lon, out.lat);
    if (!strcmp(type, "MultiPoint") || !strcmp(type, "LineString")) return centerOf(coords, false, out);
    if (!strcmp(type, "MultiLineString")) return centerOf(cJSON_GetArrayItem(coords, 0), false, out);
    if (!strcmp(type, "Polygon")) return centerOf(cJSON_GetArrayItem(coords, 0), true, out);
    if (!strcmp(type, "MultiPolygon"))
        return centerOf(cJSON_GetArrayItem(cJSON_GetArrayItem(coords, 0), 0), true, out);
    return false;
}

inline const char *skipSpaces(const char *s) {
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    return s;
}

// "22.5726, 88.3639", with or without the comma or round brackets.
inline bool readCoordinates(const char *s, Location &out) {
    bool bracket = *s == '(';
    if (bracket) s++;
    char *end;
    double lat = strtod(s, &end);
    if (end == s) return false;
    const char *next = skipSpaces(end);
    if (*next == ',') next++;
    else if (next == end) return false;
    double lon = strtod(next, &end);
    if (end == next) return false;
    next = skipSpaces(end);
    if (bracket && *next++ != ')') return false;
    if (*skipSpaces(next) != '\0' || !validLocation(lat, lon)) return false;
    out.lat = lat;
    out.lon = lon;
    return true;
}

// Returns false if the text makes no sense, and leaves `out` unchanged.
inline bool parseLocation(const char *text, Location &out) {
    if (strlen(text) > MAX_LOCATION_TEXT) return false;
    text = skipSpaces(text);

    Location found;
    bool ok = false;
    if (*text == '{') {
        if (tooDeep(text)) return false;
        cJSON *root = cJSON_Parse(text);
        ok = root != nullptr && readGeoJson(root, found);
        cJSON_Delete(root);
    } else {
        ok = readCoordinates(text, found);
    }
    if (ok) out = found;
    return ok;
}
