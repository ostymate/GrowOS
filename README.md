# GrowOS

GrowOS is an ESP32-based greenhouse climate controller built with ESP-IDF. It monitors temperature and humidity, controls grow lights and ventilation equipment, provides a local web interface, and supports Telegram alerts and commands.

## Features

- Dual temperature and humidity sensor support
- Soil temperature monitoring
- Automated ventilation and humidifier control
- Configurable grow-light schedules
- DS3231 real-time clock support
- Persistent configuration stored in ESP32 NVS
- Local responsive web interface
- Wi-Fi configuration
- Telegram bot notifications and commands
- Temperature and humidity threshold alerts
- Safe mode when both environmental sensors fail
- OTA updates with rollback protection
- Factory reset through a held button
- Reboot-reason reporting

## Hardware

### Target platform

- ESP32
- ESP-IDF
- FreeRTOS

### Wiring scheme

![GrowOS wiring scheme](scheme.svg)

### Default GPIO configuration

| Function | GPIO |
|---|---:|
| Factory reset button | 0 |
| Humidifier relay | 4 |
| Ventilation relay | 19 |
| Grow light relay | 17 |
| Main sensor power | 5 |
| Additional sensor power | 23 |
| Soil sensor data | 18 |
| DS3231 SDA | 21 |
| DS3231 SCL | 22 |
| SHT3X SDA | 25 |
| SHT3X SCL | 26 |

GPIO assignments can be modified in [`main/config.h`](main/config.h).

## Software components

- `main/main.c` — application entry point and climate-control tasks
- `main/webserver/` — embedded web server
- `main/web_interface/` — web dashboard source
- `main/wifi_manager/` — Wi-Fi setup and connection management
- `main/tg_bot/` — Telegram bot integration
- `main/commands/` — command parsing and execution
- `main/OTA/` — OTA updates and boot rollback
- `main/data_structures.h` — shared configuration and state types
- `scripts/make_interface.py` — minifies, compresses, and converts HTML into C headers
- `partitions.csv` — OTA-capable ESP32 partition layout
- `sdkconfig` — ESP-IDF configuration

## Default climate settings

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

## Building

### Prerequisites

- ESP-IDF 5.x or compatible
- CMake
- Python 3
- `pip`

ESP-IDF automatically installs the `longwires` component dependency:

```yaml
longwires:
  git: https://github.com/ostymate/longwires.git
```

### Build and flash

```bash
git clone https://github.com/ostymate/GrowOS.git
cd GrowOS
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py -p <SERIAL_PORT> flash monitor
```

Replace `<SERIAL_PORT>` with the serial device for your ESP32.

The build runs `scripts/make_interface.py`, which minifies the HTML/CSS/JavaScript, GZIP-compresses it, and generates an embedded C header in `main/web_interface/`.

## Partition layout

| Partition | Type | Size |
|---|---|---:|
| `nvs` | Data | 24 KB |
| `phy_init` | Data | 4 KB |
| `otadata` | OTA metadata | 8 KB |
| `ota_0` | Application | 1.5 MB |
| `ota_1` | Application | 1.5 MB |

## Wi-Fi setup

GrowOS starts a Wi-Fi manager and web server after initialization. Configure network credentials through the web interface or supported configuration commands.
AP creds: 
SSID: GR0S
password: qLac0-12
ip: 192.161.4.1

after wifi setup AP turns off automatically 



## Telegram integration

The Telegram bot can accept authorized users, process text commands, send threshold alerts, report reboot reasons, and report safe-mode activation.

## Factory reset

Hold the factory-reset button on **GPIO 0** for **5 seconds**. This erases NVS configuration and restarts the ESP32.

## Repository structure

```text
GrowOS/
├── main/
│   ├── OTA/
│   ├── commands/
│   ├── tg_bot/
│   ├── web_interface/
│   ├── webserver/
│   ├── wifi_manager/
│   ├── main.c
│   ├── config.h
│   ├── data_structures.h
│   └── CMakeLists.txt
├── scripts/
│   └── make_interface.py
├── CMakeLists.txt
├── partitions.csv
├── sdkconfig
└── scheme.svg
```

## License

This project is licensed under the [MIT License](LICENSE).
