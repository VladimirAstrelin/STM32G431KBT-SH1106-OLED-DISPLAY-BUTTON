#ifndef __SSD1306_CONF_H__
#define __SSD1306_CONF_H__

// Выберите семейство микроконтроллера
#define STM32G4

// Используем SPI
#define SSD1306_USE_SPI

// === НАСТРОЙКА ПИНОВ SPI ===
#define SSD1306_SPI_PORT        hspi1

// CS (Chip Select) - PB0 (используем ваш LED_Pin ножку, так как она свободна)
#define SSD1306_CS_Port         GPIOB
#define SSD1306_CS_Pin          GPIO_PIN_0

// DC (Data/Command) - PA4
#define SSD1306_DC_Port         GPIOA
#define SSD1306_DC_Pin          GPIO_PIN_4

// RES (Reset) - PA6
#define SSD1306_Reset_Port      GPIOA
#define SSD1306_Reset_Pin       GPIO_PIN_6

// === ВАЖНО: ВКЛЮЧАЕМ ПОДДЕРЖКУ SH1106 ===
#define SH1106                  1   // <- ЭТО ГЛАВНОЕ!

// === НАСТРОЙКИ ЭКРАНА ===
#define SSD1306_WIDTH           128
#define SSD1306_HEIGHT          64

// Смещение для SH1106 (обычно 2 для 128x64)
//#define SSD1306_X_OFFSET        2

// Включаем нужные шрифты
#define SSD1306_INCLUDE_FONT_6x8
#define SSD1306_INCLUDE_FONT_7x10
#define SSD1306_INCLUDE_FONT_11x18
#define SSD1306_INCLUDE_FONT_16x26

#endif /* __SSD1306_CONF_H__ */
