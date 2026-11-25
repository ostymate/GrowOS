# GrowOS

GrowOS is an ESP32 greenhouse climate controller built with ESP-IDF and FreeRTOS. It measures temperature and humidity, controls humidifier and ventilation relays, schedules grow lights, serves a responsive local dashboard, and optionally reports conditions through Telegram.

![GrowOS wiring scheme](scheme.svg)

## Highlights

- Averaged readings from two SHT3x sensors, plus DS18B20 soil temperature
- DS3231 real-time clock and configurable grow-light schedule
- Humidifier and ventilation control with configurable thresholds
- Safe mode if both primary sensors fail
- Local web dashboard and HTTP control API
- Wi-Fi station/AP setup and automatic station reconnect
- Telegram commands, authorized users, alerts, and reboot notifications
- CRC-protected configuration stored in ESP32 NVS
- OTA uploads for ESP32 partition `ota_0` / `ota_1`, rollback protection, and factory reset

## Hardware

GrowOS targets an ESP32 and uses the ESP-IDF sensor/component APIs through the `longwires` dependency.

| Function | GPIO |
|---|---:|
| Factory reset button | 0 |
| Humidifier relay | 4 |
| Grow-light relay | 17 |
| Ventilation relay | 19 |
| Main sensor power | 5 |
| Additional sensor power | 23 |
| Soil sensor data | 18 |
| DS3231 SDA | 21 |
| DS3231 SCL | 22 |
| SHT3x SDA | 25 |
| SHT3x SCL | 26 |

GPIO assignments are defined in [`main/config.h`](main/config.h). All relays should be wired through an appropriately rated relay or MOSFET driver; do not connect mains or high-current loads directly to ESP32 GPIO pins.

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

The application is disabled by default until enabled from the web interface or through a Telegram/HTTP command.

## Build and flash

### Requirements

- ESP-IDF 5.x
- CMake
- Python 3 and `pip`
- A serial adapter with a USB data cable

ESP-IDF Component Manager installs [`ostymate/longwires`](https://github.com/ostymate/longwires), which provides the sensor and RTC helpers used by this project.

```bash
idf.py set-target esp32
idf.py build
idf.py -p <SERIAL_PORT> flash monitor
```

Set `<SERIAL_PORT>` to the ESP32 serial device, for example `/dev/ttyUSB0` or `COM5`.

The build runs `scripts/make_interface.py`. It installs `minify-html` if needed, minifies `main/web_interface/main.html`, GZIP-compresses it, disables source debug mode, and generates `main/web_interface/main.html.gzip.h` for embedding in the firmware.

## Wi-Fi setup

If valid Wi-Fi credentials are not present in NVS, GrowOS starts a fallback access point and the local web server is available over HTTP.

| Setting | Default |
|---|---|
| AP SSID | `GR0S` |
| AP password | `qLac0-12` |
| AP IP address | `192.168.4.1` |

After setting station credentials, GrowOS switches to STA mode. Change the default fallback credentials in [`main/wifi_manager/wifi_manager.h`](main/wifi_manager/wifi_manager.h), especially on a shared network.

The Wi-Fi monitor retries the STA connection and restarts the device if a connection is not established for five minutes.

## Web interface and API

Open `http://192.168.4.1/` while connected to the fallback AP, or open the ESP32's station IP address after STA configuration.

| Method | Route | Purpose |
|---|---|---|
| `GET` | `/` | Embedded GrowOS dashboard |
| `GET` | `/api/status` | Live sensors, relay states, Wi-Fi, memory, RTC, and OTA state |
| `POST` | `/api/control` | Run a GrowOS text command |
| `POST` | `/doUpdate` | Upload an ESP32 firmware binary |

The control endpoint expects plain text in `command value` format:

```bash
curl -X POST http://<ESP_IP>/api/control --data-binary 'enable'
curl -X POST http://<ESP_IP>/api/control --data-binary 'temp 24'
curl -X POST http://<ESP_IP>/api/control --data-binary 'set_light_schedule 6 30 22 30'
```

Useful commands include:

| Command | Example | Effect |
|---|---|---|
| `enable` / `disable` | `enable` | Enable or disable climate control |
| `temp` | `temp 24` | Set target temperature |
| `hum` | `hum 55` | Set target humidity |
| `mintemp` / `maxtemp` | `maxtemp 28` | Set temperature alert thresholds |
| `minhum` / `maxhum` | `minhum 45` | Set humidity alert thresholds |
| `set_light_schedule` | `set_light_schedule 6 30 22 30` | Set light on/off hour and minute |
| `set_rtc_time` | `set_rtc_time 14 25` | Set DS3231 time |
| `set_wifi` | `set_wifi MySSID MyPassword` | Switch to a station network |
| `tg_on` / `tg_off` | `tg_on` | Enable or disable Telegram |
| `set_token` | `set_token <BOT_TOKEN>` | Store the Telegram bot token |
| `add_user` / `delete_user` | `add_user 123456789` | Manage authorized Telegram chat IDs |
| `reboot` / `confirm` | `reboot` then `confirm` | Reboot after confirmation |
| `confirmota` / `cancelota` | `confirmota` | Confirm or cancel a pending OTA update |

> The HTTP API and fallback AP do not currently implement authentication. Only expose GrowOS on a trusted local network.

## OTA updates

The partition layout is defined in [`partitions.csv`](partitions.csv):

| Partition | Type | Size |
|---|---|---:|
| `nvs` | Data | 24 KB |
| `phy_init` | Data | 4 KB |
| `otadata` | OTA metadata | 8 KB |
| `ota_0` | Application | 1.5 MB |
| `ota_1` | Application | 1.5 MB |

Build and upload an OTA image:

```bash
idf.py build
curl -F "file=@build/growos.bin" http://<ESP_IP>/doUpdate
```

After upload, the firmware switches partitions and reboots. Confirm the new firmware with `confirmota` or cancel with `cancelota`; GrowOS also starts a countdown for automatic rollback and tracks quick reboots after a pending OTA.

## Telegram

1. Create a Telegram bot and copy its bot token.
2. Add your Telegram chat ID with `add_user <CHAT_ID>`.
3. Save the token with `set_token <BOT_TOKEN>`.
4. Enable Telegram with `tg_on`.

Authorized users can run the same command parser. GrowOS sends reboot, temperature, humidity, and safe-mode notifications to them.

## Safe mode and factory reset

If both SHT3x sensors fail, GrowOS enters safe mode. After 60 seconds, the humidifier and ventilation outputs are turned off and grow lights are disabled until sensor readings recover.

To erase all NVS configuration and restart, hold the factory-reset button on GPIO 0 for 5 seconds.

## Project structure

```text
GrowOS/
├── main/
│   ├── main.c                 Application entry point and FreeRTOS tasks
│   ├── config.h               GPIO, timing, task, and default settings
│   ├── data_structures.h      Shared configuration and runtime state
│   ├── OTA/                   OTA upload and rollback protection
│   ├── commands/              Web/Telegram command processing
│   ├── tg_bot/                Telegram API integration
│   ├── webserver/             ESP-IDF HTTP server and routes
│   ├── web_interface/         HTML dashboard and generated GZIP header
│   └── wifi_manager/          AP/STA setup and connection monitoring
├── scripts/
│   └── make_interface.py      Minify/compress HTML at build time
├── CMakeLists.txt             ESP-IDF project definition
├── main/CMakeLists.txt        Component sources and build target
├── main/idf_component.yml     External component dependencies
├── partitions.csv             OTA partition layout
├── sdkconfig                  ESP-IDF configuration
└── scheme.svg                 Wiring diagram
```

## Runtime flow

`app_main()` initializes NVS and rollback protection, loads configuration, creates FreeRTOS tasks, initializes Wi-Fi, and starts the HTTP server. `main_logic_task` reads the two SHT3x sensors and DS18B20, reads the DS3231 clock, computes climate state, and drives the relays. State and configuration are shared through `global_state`, `global_config`, and `global_mutex`; persisted settings are saved by `nvs_updater_task`.

## License

This project is licensed under the [MIT License](LICENSE).
