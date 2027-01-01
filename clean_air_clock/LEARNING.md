# What I Will Learn

## Basic version

- **Electronics:** wiring LEDs on a breadboard, and why each one needs a resistor
- **GPIO:** controlling several output pins from code
- **Wi-Fi:** connecting the ESP32 and reconnecting when the connection drops
- **Web APIs:** sending an HTTPS request and reading the response
- **JSON:** picking the needed values out of the data
- **Timing:** using `millis()` instead of `delay()`, so the board can blink LEDs and wait for the next update at the same time
- **Decision logic:** comparing the current value with a 24-hour average to choose a color
- **Error handling:** showing a clear warning instead of trusting old data
- **Keeping secrets safe:** keeping the Wi-Fi password out of the code and git
- **Setup page:** hosting a small web page on the ESP32 and saving settings in flash

## Air quality

- The difference between PM2.5, PPM and AQI
- Why a 24-hour average can hide hourly changes
- The difference between model estimates and real sensor readings

## Later versions

- Showing live air quality on a web page
- Handling user input, such as coordinates and GeoJSON
- Reading a real dust sensor

## In one line

Get data from the internet, make a decision, and show it with hardware: the core of most IoT projects.
