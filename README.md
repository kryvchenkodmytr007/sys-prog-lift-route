# LiftRoute — реєстратор відносних висотних переходів

Навчальний проєкт із курсу «Системне програмування» (ЛР1–ЛР5).  
Власник: **Кривченко Дмитро Євгенович, ІО-32**.  
Платформа: **STM32 Nucleo-C031C6** (`STM32C031C6Tx`, STM32Cube HAL), симулятор Wokwi (форма B).

## Суть продукту

**LiftRoute** розпізнає зупинки та сегменти відносного підйому й спуску за барометричним рядом (`BMP180`) і динамікою вертикального руху (`MPU6050`), із заданням висоти поверху потенціометром та фіксацією опорного рівня кнопкою. Формат запису сегмента:

```text
segment_id, delta_h_m, direction, duration_ms, reference_id
```

Базова модель станів: `REFERENCE → STOPPED → ASCEND / DESCEND → SETTLING` (із переходами в діагностичний/деградований стан при збої датчиків).

## Склад і межі поточного етапу

- Основа репозиторію — чиста заготовка `SP-Boilerplate` для `Nucleo-C031C6` (`firmware/`, `diagram.json`, `wokwi.toml`, `Makefile`, `docker/Dockerfile`, `LICENSE`).
- ЛР1. Виконайте `make clean && make build` у корені. Відкрийте каталог у VS Code, F1 → Wokwi: Start Simulator. У терміналі видно BOOT, коди HAL і щосекундний tick. Stop зберігає lift.vcd. Для RFC2217 зарезервовано локальний порт 47220.
- Вимоги, компоненти та план етапів ЛР1–ЛР5 винесено в [PRD.md](docs/PRD.md).
- Ліцензії шаблону та бібліотек ST/CMSIS збережені у `LICENSE`, `firmware/Drivers/CMSIS/LICENSE.txt` та `firmware/Drivers/STM32C0xx_HAL_Driver/LICENSE.txt`.

## Основа проєкту

Для старту використано [приклад STM32 у Wokwi](https://github.com/wokwi/stm32-hello-wokwi) з адаптацією SP-Boilerplate.
