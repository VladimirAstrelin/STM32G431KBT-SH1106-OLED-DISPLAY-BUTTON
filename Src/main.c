/* USER CODE BEGIN Header */
/**
 * ============================================================================
 * ШАБЛОН: STM32G431 + OLED SH1106 (SPI) + КНОПКА (с антидребезгом)
 * ============================================================================
 *
 * ПЛАТА: NUCLEO-STM32G431KBTx
 *
 * ПОДКЛЮЧЕНИЕ OLED ДИСПЛЕЯ (SH1106, по протоколу SPI):
 *   - SCK (CLK)  → PA5 (SPI1_SCK)
 *   - MOSI (SDA) → PA7 (SPI1_MOSI)
 *   - DC         → PA4 (GPIO_Output)
 *   - RST        → PA6 (GPIO_Output)
 *   - CS         → PB0 (GPIO_Output)
 *   - VCC        → 3.3V
 *   - GND        → GND
 *
 * ПОДКЛЮЧЕНИЕ КНОПКИ:
 *   - Один контакт → PA0 (GPIO_Input с Pull-up)
 *   - Второй контакт → GND
 *
 * ПРИНЦИП РАБОТЫ:
 *   - Внутренняя подтяжка (Pull-up) подтягивает PA0 к 3.3V
 *   - При нажатии кнопки пин замыкается на GND → уровень LOW (0)
 *   - При отпускании пин возвращается к HIGH (1)
 *   - Антидребезг 50 мс отсеивает ложные срабатывания
 *
 * ============================================================================
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"  // HAL библиотека и конфигурация пинов

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include "ssd1306.h"             // Драйвер OLED дисплея SH1106/SSD1306
#include "ssd1306_fonts.h"       // Шрифты для дисплея (7x10, 16x26 и др.)

#include <stdio.h>               // Для sprintf() - преобразование чисел в строки
#include <stdbool.h>             // Для типа bool (true/false)
#include <string.h>              // Для строковых функций (опционально)

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

// Структура для работы с кнопкой
// Инкапсулирует все данные, необходимые для обработки кнопки
typedef struct {
    bool currentState;           // Текущее стабильное состояние (после антидребезга)
                                 // true = нажата, false = отпущена (в зависимости от BUTTON_PRESSED)

    bool lastReadState;          // Последнее прочитанное состояние с пина (без антидребезга)
                                 // Используется для обнаружения изменений

    bool pressedFlag;            // Флаг однократного нажатия
                                 // Устанавливается в true при нажатии, сбрасывается после обработки

    uint32_t lastDebounceTime;   // Время (в миллисекундах) последнего изменения состояния
                                 // Используется для отсчета задержки антидребезга

    uint32_t debounceDelay;      // Задержка антидребезга в миллисекундах
                                 // Обычно 50 мс достаточно для большинства кнопок

    uint32_t pressCount;         // Счетчик количества нажатий
                                 // Увеличивается при каждом нажатии
} Button_HandleTypeDef;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

// Определяем логические уровни кнопки
// BUTTON_PRESSED = 0, потому что кнопка замыкает пин на GND (активный уровень LOW)
// BUTTON_RELEASED = 1, потому что внутренняя подтяжка тянет пин к 3.3V
#define BUTTON_PRESSED   0      // Нажато: уровень LOW (0)
#define BUTTON_RELEASED  1      // Отпущено: уровень HIGH (1)

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

// Вспомогательный макрос для проверки нажатия
// Используется для читаемости кода
#define IS_BUTTON_PRESSED(hbutton) ((hbutton)->currentState == BUTTON_PRESSED)

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi1; // Дескриптор SPI1 (генерируется CubeMX)

/* USER CODE BEGIN PV */

// Глобальный экземпляр кнопки
Button_HandleTypeDef hButton; // Экземпляр структуры кнопки

// Буфер для строк (для отображения чисел)
char strBuffer[32]; // Буфер для преобразования чисел в строки

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
// Функции инициализации (генерируются CubeMX)
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);

/* USER CODE BEGIN PFP */

// Прототипы функций для работы с кнопкой
void Button_Init(Button_HandleTypeDef *hbutton, uint32_t debounceDelay);
void Button_Update(Button_HandleTypeDef *hbutton);
bool Button_IsPressed(Button_HandleTypeDef *hbutton);
bool Button_IsReleased(Button_HandleTypeDef *hbutton);
bool Button_GetPressEvent(Button_HandleTypeDef *hbutton);
void Button_ClearPressEvent(Button_HandleTypeDef *hbutton);

// Прототипы функций дисплея ( Функция обновления дисплея )
void Display_Update(Button_HandleTypeDef *hbutton);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* ============================================================================
 * РЕАЛИЗАЦИЯ ФУНКЦИЙ ДЛЯ КНОПКИ
 * ============================================================================ */

/**
 * @brief Инициализация кнопки
 * @param hbutton - указатель на структуру кнопки
 * @param debounceDelay - задержка антидребезга в миллисекундах (рекомендуется 50)
 *
 * Читает начальное состояние пина и заполняет структуру начальными значениями.
 * Важно: начальное состояние читается РЕАЛЬНОЕ, а не принудительно устанавливается.
 */
void Button_Init(Button_HandleTypeDef *hbutton, uint32_t debounceDelay) {
    // Читаем текущее состояние пина (используем константы, сгенерированные CubeMX)
    // BUTTON_PIN_GPIO_Port = GPIOA, BUTTON_PIN_Pin = GPIO_PIN_0
    uint32_t initialReading = HAL_GPIO_ReadPin(BUTTON_PIN_GPIO_Port, BUTTON_PIN_Pin);

    // Заполняем структуру
    hbutton->currentState = initialReading;   // Начальное состояние кнопки
    hbutton->lastReadState = initialReading;  // Последнее прочитанное состояние
    hbutton->pressedFlag = false;             // Флаг нажатия сброшен
    hbutton->lastDebounceTime = 0;            // Время последнего изменения
    hbutton->debounceDelay = debounceDelay;   // Задержка антидребезга
    hbutton->pressCount = 0;                  // Счетчик нажатий
}

// ============================================================================
// ОБНОВЛЕНИЕ СОСТОЯНИЯ КНОПКИ (вызывать в главном цикле)
// ============================================================================
/**
 * @brief Обновление состояния кнопки (вызывать в главном цикле)
 * @param hbutton - указатель на структуру кнопки
 *
 * Реализует антидребезг и отслеживает изменения состояния кнопки.
 * Алгоритм:
 *   1. Читаем текущее состояние пина
 *   2. Если состояние изменилось - сбрасываем таймер
 *   3. Если сигнал стабилен в течение debounceDelay - принимаем новое состояние
 *   4. При нажатии увеличиваем счетчик и устанавливаем флаг
 */
void Button_Update(Button_HandleTypeDef *hbutton) {
    // Читаем текущее состояние пина
    uint32_t currentReading = HAL_GPIO_ReadPin(BUTTON_PIN_GPIO_Port, BUTTON_PIN_Pin);

    // Если состояние изменилось - сбрасываем таймер
    // Это означает, что кнопка начала "дребезжать"
    if (currentReading != hbutton->lastReadState) {
        hbutton->lastDebounceTime = HAL_GetTick();  // HAL_GetTick() = миллисекунды с запуска
    }

    // Если прошло достаточно времени (сигнал стабилизировался)
    if ((HAL_GetTick() - hbutton->lastDebounceTime) > hbutton->debounceDelay) {

        // Если состояние действительно изменилось (не просто дребезг)
        if (currentReading != hbutton->currentState) {
            // Принимаем новое состояние как стабильное
            hbutton->currentState = currentReading;

            // Если кнопка была НАЖАТА (LOW, то есть BUTTON_PRESSED)
            if (hbutton->currentState == BUTTON_PRESSED) {
                hbutton->pressCount++;              // Увеличиваем счетчик
                hbutton->pressedFlag = true;        // Устанавливаем флаг нажатия
            }
            // При отпускании (BUTTON_RELEASED) ничего не делаем
        }
    }

    // Сохраняем текущее состояние как "последнее прочитанное" для следующего цикла
    hbutton->lastReadState = currentReading;
}

// ============================================================================
// ПРОВЕРКА: КНОПКА НАЖАТА В ДАННЫЙ МОМЕНТ?
// ============================================================================
/**
 * @brief Проверка: кнопка НАЖАТА в данный момент?
 * @param hbutton - указатель на структуру кнопки
 * @return true - нажата, false - отпущена
 */
bool Button_IsPressed(Button_HandleTypeDef *hbutton) {
    return (hbutton->currentState == BUTTON_PRESSED);
}

// ============================================================================
// ПРОВЕРКА: КНОПКА ОТПУЩЕНА В ДАННЫЙ МОМЕНТ?
// ============================================================================
/**
 * @brief Проверка: кнопка ОТПУЩЕНА в данный момент?
 * @param hbutton - указатель на структуру кнопки
 * @return true - отпущена, false - нажата
 */
bool Button_IsReleased(Button_HandleTypeDef *hbutton) {
    return (hbutton->currentState == BUTTON_RELEASED);
}

// ============================================================================
// ПРОВЕРКА: БЫЛО ЛИ НАЖАТИЕ (ОДНОКРАТНОЕ СОБЫТИЕ)
// ============================================================================
/**
 * @brief Проверка: БЫЛО ЛИ НАЖАТИЕ (однократное событие)
 * @param hbutton - указатель на структуру кнопки
 * @return true - было нажатие, false - не было
 *
 * Используется для обработки нажатий как событий.
 * Флаг сбрасывается после вызова Button_ClearPressEvent().
 */
bool Button_GetPressEvent(Button_HandleTypeDef *hbutton) {
    bool result = hbutton->pressedFlag;
    return result;
}

// ============================================================================
// СБРОС ФЛАГА НАЖАТИЯ (ВЫЗЫВАТЬ ПОСЛЕ ОБРАБОТКИ СОБЫТИЯ)
// ============================================================================
/**
 * @brief Сброс флага нажатия
 * @param hbutton - указатель на структуру кнопки
 *
 * Должен вызываться ПОСЛЕ обработки события нажатия.
 * Без этого флаг останется true, и событие будет обрабатываться многократно.
 */
void Button_ClearPressEvent(Button_HandleTypeDef *hbutton) {
    hbutton->pressedFlag = false;
}

// ============================================================================
// ОБНОВЛЕНИЕ ДИСПЛЕЯ (ВЫВОД СТАТУСА КНОПКИ)
// ============================================================================
/**
 * @brief Обновление дисплея
 * @param hbutton - указатель на структуру кнопки
 *
 * Выводит на OLED:
 *   - Заголовок
 *   - Состояние кнопки (PRESSED/RELEASED)
 *   - Счетчик нажатий
 *   - Информацию о пине
 */
void Display_Update(Button_HandleTypeDef *hbutton) {
    // Очищаем весь экран (буфер дисплея)
    ssd1306_Fill(Black);

    // ========== ЗАГОЛОВОК ==========
    // Устанавливаем курсор на позицию (10 пикселей от левого края, 0 от верхнего)
    ssd1306_SetCursor(10, 0);
    // Выводим строку шрифтом 7x10 белым цветом
    ssd1306_WriteString("BUTTON STATUS", Font_7x10, White);

    // ========== ЛИНИЯ-РАЗДЕЛИТЕЛЬ ==========
    // Рисуем тонкую горизонтальную линию на высоте 12 пикселей
    // ssd1306_DrawPixel(x, y, color) - рисует один пиксель
    for(int i = 0; i < 128; i++) {
        ssd1306_DrawPixel(i, 12, White);
    }

    // ========== СОСТОЯНИЕ КНОПКИ ==========
    ssd1306_SetCursor(10, 22);           // Курсор на (10, 22)
    ssd1306_WriteString("State:", Font_7x10, White);

    ssd1306_SetCursor(70, 22);           // Курсор для значения
    if (Button_IsPressed(hbutton)) {
        ssd1306_WriteString("PRESSED", Font_7x10, White);
    } else {
        ssd1306_WriteString("RELEASED", Font_7x10, White);
    }

    // ========== СЧЕТЧИК НАЖАТИЙ ==========
    ssd1306_SetCursor(10, 38);
    ssd1306_WriteString("Clicks:", Font_7x10, White);

    // Преобразуем число в строку (sprintf - стандартная функция из stdio.h)
    // %lu - формат для unsigned long (uint32_t)
    sprintf(strBuffer, "%lu", hbutton->pressCount);
    ssd1306_SetCursor(70, 38);
    ssd1306_WriteString(strBuffer, Font_7x10, White);

    // ========== ИНФОРМАЦИЯ О ПИНЕ ==========
    ssd1306_SetCursor(10, 54);
    ssd1306_WriteString("GPIO: PA0", Font_7x10, White);

    // ========== ОТПРАВКА НА ДИСПЛЕЙ ==========
    // ВАЖНО! Без этого вызова на экране ничего не появится
    // ssd1306_UpdateScreen() отправляет содержимое буфера на физический дисплей
    ssd1306_UpdateScreen();
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */

  /* ========== 1. ИНИЦИАЛИЗАЦИЯ HAL ========== */
  HAL_Init();                    // Инициализация аппаратной абстракции STM32

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */

  /* ========== 2. НАСТРОЙКА СИСТЕМНОЙ ЧАСТОТЫ ========== */
  SystemClock_Config();          // Настройка тактирования (генерируется CubeMX)

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */

  /* ========== 3. ИНИЦИАЛИЗАЦИЯ ПЕРИФЕРИИ ========== */
  MX_GPIO_Init();                // Инициализация GPIO (генерируется CubeMX)
  MX_SPI1_Init();                // Инициализация SPI1 для дисплея (генерируется CubeMX)

  /* USER CODE BEGIN 2 */

  /* ========== 4. ИНИЦИАЛИЗАЦИЯ ДИСПЛЕЯ ========== */
  ssd1306_Init();                // Запуск OLED дисплея

  /* ========== 5. ИНИЦИАЛИЗАЦИЯ КНОПКИ ========== */
  Button_Init(&hButton, 50);     // Антидребезг 50 миллисекунд

  /* ========== 6. ПРИВЕТСТВЕННЫЙ ЭКРАН ========== */
  ssd1306_Fill(Black);                                            // Очистка
  ssd1306_SetCursor(20, 10);                                      // Курсор для большого текста
  ssd1306_WriteString("STM32G431", Font_16x26, White);            // Крупный шрифт
  ssd1306_SetCursor(25, 40);                                      // Курсор для мелкого текста
  ssd1306_WriteString("Button Test", Font_7x10, White);           // Мелкий шрифт
  ssd1306_UpdateScreen();                                         // Отправка на дисплей

  // Задержка перед началом работы
  HAL_Delay(2000);

  /* ========== 7. ПЕРВЫЙ ВЫВОД ОСНОВНОГО ЭКРАНА ========== */
  Display_Update(&hButton);      // Показываем состояние кнопки

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */

  /* ============================================================================
   * ОСНОВНОЙ БЕСКОНЕЧНЫЙ ЦИКЛ
   * ============================================================================ */
  // static переменная сохраняет значение между вызовами цикла
  static bool lastDisplayedState = BUTTON_RELEASED;  // Последнее отображенное состояние

  while (1)
  {
	    // ========== ОБРАБОТКА КНОПКИ ==========
	    Button_Update(&hButton); // // Читаем пин и обрабатываем антидребезг

        // ---------- ОБНОВЛЕНИЕ ДИСПЛЕЯ ----------
        // Получаем текущее состояние кнопки
        bool currentState = hButton.currentState;

        // Обновляем дисплей в двух случаях:
        // 1. Состояние кнопки ИЗМЕНИЛОСЬ (нажата/отпущена)
        // 2. Было НАЖАТИЕ (для обновления счетчика)
        if (currentState != lastDisplayedState || Button_GetPressEvent(&hButton)) {
            Display_Update(&hButton);          // Перерисовываем экран
            lastDisplayedState = currentState; // Запоминаем отображенное состояние
            Button_ClearPressEvent(&hButton);  // Сбрасываем флаг нажатия
        }

	    // Небольшая задержка для стабильности
	    HAL_Delay(20);

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV6;
  RCC_OscInitStruct.PLL.PLLN = 85;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_32;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 7;
  hspi1.Init.CRCLength = SPI_CRC_LENGTH_DATASIZE;
  hspi1.Init.NSSPMode = SPI_NSS_PULSE_ENABLE;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4|GPIO_PIN_6, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|LED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : BUTTON_PIN_Pin */
  GPIO_InitStruct.Pin = BUTTON_PIN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(BUTTON_PIN_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : PA4 PA6 */
  GPIO_InitStruct.Pin = GPIO_PIN_4|GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PB0 LED_Pin */
  GPIO_InitStruct.Pin = GPIO_PIN_0|LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
