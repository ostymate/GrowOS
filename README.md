# GrowOS

GrowOS is a greenhouse climate controller for ESP32. It monitors temperature and humidity, controls ventilation and humidifiers, schedules grow lights, and provides a local web dashboard and telegram bot.


## Features

- Two SHT3x environmental sensors
- DS18B20 soil-temperature sensor
- DS3231 real-time clock
- Grow-light scheduling
- Automatic ventilation and humidifier control
- Local web dashboard
- Wi-Fi configuration
- Telegram notifications and commands
- OTA firmware updates with rollback protection
- CRC-protected settings stored in NVS
- Factory reset support

## Hardware

![GrowOS wiring scheme](scheme.svg)

GPIO assignments can be changed in [`main/config.h`](main/config.h). Use suitable relay or MOSFET modules for mains-powered equipment.

## Default settings

| Setting | Default |
|---|---:|
| Target temperature | 25 °C |
| Target humidity | 50% |
| Minimum temperature | 21 °C |
| Maximum temperature | 27 °C |
| Minimum humidity | 40% |
| Maximum humidity | 60% |
| Light on | 05:30 |
| Light off | 23:30 |

## Build and flash

### Requirements

- ESP-IDF 5.x or 6.x
- CMake
- Python 3
- A USB serial cable

### Commands

```bash
git clone https://github.com/ostymate/GrowOS.git
cd GrowOS
idf.py set-target esp32
idf.py build
idf.py -p <SERIAL_PORT> flash monitor
```

Replace `<SERIAL_PORT>` with your ESP32 port, such as `/dev/ttyUSB0` or `COM5`.

## Wi-Fi setup

On first boot or after factory reset GrowOS opens an access point:

- **SSID:** `GR0S`
- **Password:** `qLac0-12`
- **Address:** `192.168.4.1`

Connect to the access point and open `http://192.168.4.1/` in a browser. Use the dashboard to enter your Wi-Fi network credentials.

AP disabled after successful wifi connection.

The fallback credentials are defined in [`main/wifi_manager/wifi_manager.h`](main/wifi_manager/wifi_manager.h).

## Using the web dashboard

After Wi-Fi setup, open the ESP32's IP address shown in your router dashboard.

GrowOS dashboard lets you:

- View temperature and humidity
- Check sensor and relay status
- Change climate thresholds
- Configure the grow-light schedule
- Set Wi-Fi credentials
- Configure Telegram
- Upload firmware updates

## Telegram

1. Create a Telegram bot and copy its token.
2. Set the bot token and enable Telegram in the dashboard.
3. Send a message to this bot to obtain your Telegram chat ID.
4. Add the chat ID in user list from the dashboard

GrowOS can send climate alerts, warnings and status.

## OTA updates

Build the firmware and upload `build/growos.bin` through the dashboard

GrowOS provides rollback protection after an OTA update. Confirm the working firmware with `confirmota`, or cancel the update with `cancelota` in 60 second after upload or do nothing and rollback takes effect.

## Factory reset

Hold the factory-reset button on **GPIO 0** for **5 seconds**. GrowOS will erase its saved configuration and restart.

