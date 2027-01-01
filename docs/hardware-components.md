# Підключення LiftRoute

Спільна земля та логіка 3,3 В. PA13/14 залишаються SWD. Частоти від HSI48 без поділу на AHB і APB. Модель [Nucleo](https://docs.wokwi.com/parts/board-st-nucleo-c031c6) використовує LD4. Розкладка LQFP48 за [ST DS13867, с. 32–36](https://www.st.com/resource/en/datasheet/stm32c031g6.pdf#page=32).

| Пристрій і лінії | Умови, регістри та живлення | Першоджерело |
|---|---|---|
| USART2 PA2 TX, PA3 RX | AF1, 115200, 8N1, TX → RX монітора. PA5 вихід LD4. | [ST, табл. 13](https://www.st.com/resource/en/datasheet/stm32c031g6.pdf#page=35) |
| BMP180, PB8 SCL, PB9 SDA | I²C1 AF6, open drain, 100 кГц, 0x77. 0xD0 → 0x55, 0xAA…BF містять 11 коефіцієнтів. Запис 0x2E або 0x34 у 0xF4, витримка до 4,5 мс за OSS=0, дані з 0xF6. До 1 мА під час перетворення. | [Bosch BST-BMP180-DS000-09, с. 6, 13–15, 18, 21–22](https://cdn-shop.adafruit.com/datasheets/BST-BMP180-DS000-09.pdf#page=6) |
| MPU6050, ті ж SCL/SDA | AD0 → GND, 0x68. WHO_AM_I 0x75 → 0x68. Пробудження 0x6B, діапазони 0x1B/1C, дані 0x3B…48. VDD та VLOGIC 3,3 В. 3,9 мА типово з DMP. | [InvenSense PS, с. 14](https://cdn.sparkfun.com/assets/a/4/6/8/e/MPU_6050.pdf#page=14), [RM, с. 7–8, 30, 41, 46](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf#page=7) |
| Потенціометр, PA0 | ADC1 IN0, крайні виводи 3V3 і GND, повзунок 0…3,3 В. 10 кОм дає 0,33 мА і 1,09 мВт. | [Bourns 3386, с. 1](https://www.bourns.com/docs/product-datasheets/3386.pdf) |
| REF, PA1 | Вхід із підтяжкою до 3V3, натискання замикає на GND. Для B3F-G передбачити 10 кОм зовні, 0,33 мА плюс внутрішня підтяжка. | [Omron B3F, с. 3](https://omronfs.omron.com/en_US/ecb/products/pdf/en-b3f.pdf#page=3) |
| microSD, PB3 SCK, PB4 DO, PB5 DI, PB6 CS | AF0 SPI1, режим 0, 48 МГц / 128 = 375 кГц для входу в SPI, CS активний низьким рівнем. CMD0, CMD8, CMD55/ACMD41, CMD58, CMD17/24. Потрібен окремий образ без даних користувача. | [ST, табл. 15](https://www.st.com/resource/en/datasheet/stm32c031g6.pdf#page=36), [SanDisk, розд. 2 і 5](https://manuals.plus/m/b77da85e0868bfe065bbeb895cac4e4d7afae20a9c40ad089f44604e667c71d8), [модель](https://docs.wokwi.com/parts/wokwi-microsd-card) |

На SCL та SDA потрібна одна пара підтяжок до 3,3 В з урахуванням резисторів модулів. Дві лінії по 4,7 кОм дають разом до 1,41 мА. Орієнтир для карти у стандартному режимі 100 мА, разом із периферією близько 107 мА без плати. Пускові піки карти залежать від виробу. Для окремого стенда доцільне стабілізоване джерело карти зі спільною землею. Симуляція не вимірює запас стабілізатора.
