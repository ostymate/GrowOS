# GrowOS

GrowOS is a greenhouse climate controller for ESP32. It monitors temperature and humidity, controls ventilation and humidifiers, schedules grow lights, and provides a local web dashboard.

![GrowOS wiring scheme](scheme.svg)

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

| Function | GPIO |
|---|---:|
| Factory reset | 0 |
| Humidifier relay | 4 |
| Grow-light relay | 17 |
| Ventilation relay | 19 |
| Main sensor power | 5 |
| Additional sensor power | 23 |
| Soil sensor | 18 |
| DS3231 SDA | 21 |
| DS3231 SCL | 22 |
| SHT3x SDA | 25 |
| SHT3x SCL | 26 |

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

- ESP-IDF 5.x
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

ESP-IDF automatically installs the `longwires` component dependency used by the sensor drivers.

## Wi-Fi setup

On first boot—or when saved credentials are unavailable—GrowOS opens a fallback access point:

- **SSID:** `GR0S`
- **Password:** `qLac0-12`
- **Address:** `192.168.4.1`

Connect to the access point and open `http://192.168.4.1/` in a browser. Use the dashboard to enter your Wi-Fi network credentials.

The fallback credentials are defined in [`main/wifi_manager/wifi_manager.h`](main/wifi_manager/wifi_manager.h).

## Using the web dashboard

After Wi-Fi setup, open the ESP32's IP address shown in the dashboard or serial monitor.

The dashboard lets you:

- View temperature and humidity
- Check sensor and relay status
- Change climate thresholds
- Configure the grow-light schedule
- Set Wi-Fi credentials
- Configure Telegram
- Upload firmware updates

## Telegram

1. Create a Telegram bot and copy its token.
2. Send a message to the bot to obtain your Telegram chat ID.
3. Add the chat ID from the dashboard or with `add_user <CHAT_ID>`.
4. Set the bot token and enable Telegram.

GrowOS can send climate alerts, safe-mode warnings, and reboot reasons.

## OTA updates

Build the firmware and upload `build/growos.bin` through the dashboard or API:

```bash
idf.py build
curl -F "file=@build/growos.bin" http://<ESP_IP>/doUpdate
```

GrowOS provides rollback protection after an OTA update. Confirm the working firmware with `confirmota`, or cancel the update with `cancelota`.

| Partition | Size |
|---|---:|
| `nvs` | 24 KB |
| `phy_init` | 4 KB |
| `otadata` | 8 KB |
| `ota_0` | 1.5 MB |
| `ota_1` | 1.5 MB |

## Factory reset

Hold the factory-reset button on **GPIO 0** for **5 seconds**. GrowOS will erase its saved configuration and restart.

## Project structure

```text
GrowOS/
├── main/
│   ├── main.c                 Main application and control tasks
│   ├── config.h               Pins and default settings
│   ├── OTA/                   Firmware updates and rollback
│   ├── commands/              Web and Telegram commands
│   ├── tg_bot/                Telegram integration
│   ├── web_interface/         Local dashboard
│   ├── webserver/             HTTP server
│   └── wifi_manager/          Wi-Fi setup
├── scripts/make_interface.py  Builds the embedded dashboard
├── partitions.csv             OTA partition layout
├── scheme.svg                 Wiring diagram
└── sdkconfig                  ESP-IDF configuration
```

## License

This project is licensed under the [MIT License](LICENSE).
