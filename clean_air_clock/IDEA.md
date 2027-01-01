# Clean Air Clock

A small ESP32 device that shows whether now is a good time to go outside, based on
live PM2.5 (fine dust) estimates for Kolkata.

## The problem

Kolkata's AQI can stay near 200 all day, so every hour looks equally bad. The particle
part of the US AQI is averaged over 24 hours, which hides the hourly changes.

On 1 January 2027, Open-Meteo's estimates for Kolkata were:

| Time    | PM2.5 (µg/m³) | US AQI  |
|---------|---------------|---------|
| 12-2 am | 149-157       | 200-204 |
| 3-8 am  | 114-144       | 197-199 |
| 9 am-5 pm | 56-94       | 196-201 |
| 6 pm    | 123           | 195     |
| 7-11 pm | 150-202       | 193-196 |

The AQI barely moved, while PM2.5 more than tripled between afternoon and night.
That is why the LEDs follow PM2.5 and not AQI.

## How it works

1. Connect to Wi-Fi.
2. Every 15 minutes, get hourly PM2.5 from Open-Meteo (free, no API key).
3. Compare the current value with the average of the last 24 hours.
4. Light one LED:

| LED          | Condition                     | Meaning                            |
|--------------|-------------------------------|------------------------------------|
| Green        | More than 20% below average   | Cleaner than usual, better time to go out |
| Yellow       | Within 20% of average         | About normal                       |
| Red          | More than 20% above average   | Worse than usual, better to stay in |
| All blinking | No Wi-Fi or no fresh data     | Don't trust the light              |
| Yellow blinking | Setup page is open         | Enter your Wi-Fi details           |

## Parts

- ESP32 DevKit
- 3 LEDs (green, yellow, red)
- 3 x 220 ohm resistors
- Breadboard and jumper wires

## Wiring

![Circuit diagram: three LEDs, each with a 220 ohm resistor, on GPIO 25, 26 and 27, sharing one GND rail](docs/circuit_diagram.png)

```
GPIO 25 -- 220 ohm -- green LED  -- GND
GPIO 26 -- 220 ohm -- yellow LED -- GND
GPIO 27 -- 220 ohm -- red LED    -- GND
```

One resistor per LED. The long leg faces the resistor, the short leg goes to GND.

## Data source

Kolkata: latitude 22.5726, longitude 88.3639

```
https://air-quality-api.open-meteo.com/v1/air-quality?latitude=22.5726&longitude=88.3639&current=pm2_5,us_aqi&hourly=pm2_5&past_hours=23&forecast_hours=25&timeformat=unixtime&timezone=auto
```

## Wi-Fi setup

1. When only the yellow LED blinks, join the Wi-Fi `CleanAirClock-Setup` (password `cleanair123`).
2. Open `http://192.168.4.1`, then enter your home Wi-Fi name and password (2.4 GHz only).

The details are saved on the ESP32 and never go into the code. To change them later,
hold the BOOT button for 3 seconds while it is running.

## Live page

On the same Wi-Fi, open `http://cleanairclock.local` (or the IP address shown in Serial).
The `.local` name doesn't work on every network. If it fails, use the IP address, and
reserve it in the router's DHCP settings so it doesn't change.
It shows PM2.5, the 24-hour average, the US AQI and the cleanest 3 hours in the next day.

To change the place, paste one of these into the location box:

- Coordinates: `22.5726, 88.3639` (latitude first)
- GeoJSON, up to 4000 characters. An area uses its center, and if there are several
  shapes, the first one is used.

Anyone on the same Wi-Fi can open the page and change the location.

## Limits

- It does not measure the air. It shows estimates from a model, not a sensor on your street.
- Green means "better than usual", not "safe". Even the cleanest hour above (56 µg/m³)
  is well over the WHO 24-hour guideline of 15 µg/m³.
- The AQI here is the US scale, so it won't match India's CPCB AQI.

## Build plan

Done:

- [x] Test the three LEDs
- [x] Connect to Wi-Fi and print PM2.5 in Serial
- [x] Make the LEDs follow the data
- [x] Wi-Fi setup page
- [x] Live page with current PM2.5, AQI and the best time to go out
- [x] Coordinates and GeoJSON input

Later:

- [ ] Real dust sensor (such as the PMS5003)
