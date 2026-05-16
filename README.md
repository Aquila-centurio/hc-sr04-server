```markdown
# HC-SR04 Monitor

ESP32-C3 + ультразвуковой датчик HC-SR04. Измеряет расстояние, отправляет данные на Flask сервер, отображает график в браузере.

## Стек
- ESP32-C3
- Python + Flask
- Chart.js
- Docker

## Дашборд
https://web-production-2efdc.up.railway.app

## Запуск сервера локально
```bash
docker compose up -d
```

## Прошивка ESP32
Открыть скетч в Arduino IDE, указать свои данные:
```cpp
const char* ssid1 = "ИМЯ_СЕТИ";
const char* pass1 = "ПАРОЛЬ";
const char* url1  = "https://web-production-2efdc.up.railway.app/data";
```
Загрузить через `Ctrl+U`.

## Схема подключения
| HC-SR04 | ESP32-C3 |
|---------|----------|
| VCC     | 3.3V     |
| GND     | GND      |
| TRIG    | GPIO 5   |
| ECHO    | GPIO 3   |
```
https://web-production-2efdc.up.railway.app/



-----
В папке Локал код платы для локального сайта