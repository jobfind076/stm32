/*
Підключення пінів (SPI1 Slave):
• PA4 — SPI1_NSS (Chip Select, підключається до CS майстра)
• PA5 — SPI1_SCK (Тактування, підключається до SCK майстра)
• PA6 — SPI1_MISO (Вихід даних з STM32 на майстер)
• PA7 — SPI1_MOSI (Вхід команд від майстра на STM32)

Як працює протокол BME280 по SPI:
1. Майстер опускає CS в 0 (переривання EXTI4 на STM32).
2. Перший байт від майстра — адреса регістра. Біт 7 визначає операцію: 1 = читання, 0 = запис.
3. При читанні BME280 автоматично інкрементує адресу регістра на кожному наступному байті (Burst Read), поки CS
залишається в 0.
4. У коді зашиті реальні заводські калібрувальні коефіцієнти Bosch та «сирі» значення АЦП,
   які після формул компенсації дадуть приблизно: ~25.0 °C, ~1013.25 гПа, ~50.0 % вологості.

Важливі нюанси при тестуванні:
• Режим SPI: BME280 підтримує SPI Mode 0 (CPOL=0, CPHA=0) та Mode 3 (CPOL=1, CPHA=1).
  У коді налаштовано Mode 0 — переконайтеся, що ваш SPI Master використовує той самий режим.
• Швидкість SPI Master: Оскільки обробка кожного байта відбувається в перериванні HAL,
  на перших тестах встановіть частоту тактування SPI на майстрі не вище 500 кГц – 1 МГц,
  щоб STM32 встигав підготувати наступний байт у регістр даних.
*/

#include "stm32f4xx_hal.h"
#include <string.h>

SPI_HandleTypeDef hspi1;

/* Карта регістрів BME280 (адреси 0x00 - 0xFF) */
uint8_t bme280_regs[256];

/* Змінні стану SPI транзакції */
volatile uint8_t reg_addr = 0;
volatile uint8_t is_first_byte = 1;
volatile uint8_t is_read_op = 0;

void LED_Init();
void SystemClock_Config();
static void MX_GPIO_Init();
static void MX_SPI1_Init();
void BME280_Init_Registers();

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    BME280_Init_Registers();
    MX_SPI1_Init();

    LED_Init();

    /* Увімкнення переривання SPI по прийому байта (RXNE) та самого SPI */
    __HAL_SPI_ENABLE_IT(&hspi1, SPI_IT_RXNE);
    __HAL_SPI_ENABLE(&hspi1);

    while (1)
    {
        // Перемикання стану світлодіода на PC13
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);

        /* Тут можна динамічно змінювати дані в регістрах 0xF7..0xFE
           для імітації зміни температури, тиску чи вологості */
        HAL_Delay(500);
    }
}

void LED_Init(void)
{
    // Вмикаємо тактування порту C
    __HAL_RCC_GPIOC_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_PIN_13;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP; // Вихід Push-Pull
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    // Вимикаємо світлодіод на старті (інверсна логіка: HIGH = вимкнено)
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
}

/* Ініціалізація віртуальних регістрів BME280 */
void BME280_Init_Registers(void)
{
    memset(bme280_regs, 0x00, sizeof(bme280_regs));

    /* 1. Ідентифікатор чипа BME280 (завжди 0x60) */
    bme280_regs[0xD0] = 0x60;

    /* 2. Статус (0x00 = вимірювання завершено, дані готові) */
    bme280_regs[0xF3] = 0x00;

    /* 3. Калібрувальні коефіцієнти (типові значення для коректного розрахунку) */
    // Температура (dig_T1..T3) в 0x88..0x8D
    bme280_regs[0x88] = 0x70;
    bme280_regs[0x89] = 0x6B; // dig_T1 = 27504
    bme280_regs[0x8A] = 0x43;
    bme280_regs[0x8B] = 0x67; // dig_T2 = 26435
    bme280_regs[0x8C] = 0x18;
    bme280_regs[0x8D] = 0xFC; // dig_T3 = -1000

    // Тиск (dig_P1..P9) в 0x8E..0x9F
    bme280_regs[0x8E] = 0x7D;
    bme280_regs[0x8F] = 0x8E; // dig_P1 = 36477
    bme280_regs[0x90] = 0x43;
    bme280_regs[0x91] = 0xD6; // dig_P2 = -10685
    bme280_regs[0x92] = 0xD0;
    bme280_regs[0x93] = 0x0B; // dig_P3 = 3024

    // Вологість (dig_H1..H6) в 0xA1 та 0xE1..0xE7
    bme280_regs[0xA1] = 0x4B; // dig_H1 = 75
    bme280_regs[0xE1] = 0x6A;
    bme280_regs[0xE2] = 0x01; // dig_H2 = 362
    bme280_regs[0xE3] = 0x00; // dig_H3 = 0
    bme280_regs[0xE4] = 0x13;
    bme280_regs[0xE5] = 0x04; // dig_H4
    bme280_regs[0xE6] = 0x00;
    bme280_regs[0xE7] = 0x1E; // dig_H5, H6

    /* 4. Сирі дані вимірювань (ADC raw values) */
    // Тиск: 0xF7 (msb), 0xF8 (lsb), 0xF9 (xlsb) -> ~1000 гПа
    bme280_regs[0xF7] = 0x65;
    bme280_regs[0xF8] = 0x5A;
    bme280_regs[0xF9] = 0xC0;

    // Температура: 0xFA (msb), 0xFB (lsb), 0xFC (xlsb) -> ~25.0 °C
    bme280_regs[0xFA] = 0x7E;
    bme280_regs[0xFB] = 0xED;
    bme280_regs[0xFC] = 0x00;

    // Вологість: 0xFD (msb), 0xFE (lsb) -> ~50%
    bme280_regs[0xFD] = 0x66;
    bme280_regs[0xFE] = 0x66;
}

/* Обробник переривання SPI1 */
void SPI1_IRQHandler(void)
{
    if (__HAL_SPI_GET_FLAG(&hspi1, SPI_FLAG_RXNE))
    {
        uint8_t rx_byte = (uint8_t)(hspi1.Instance->DR);

        if (is_first_byte)
        {
            is_first_byte = 0;
            is_read_op = (rx_byte & 0x80) ? 1 : 0; // Біт 7: 1 = Read, 0 = Write
            reg_addr = rx_byte;                    // & 0x7F;             // Біти 0..6: адреса регістра

            if (is_read_op)
            {
                /* Завантажуємо перший байт відповіді в регістр даних для наступного такту */
                hspi1.Instance->DR = bme280_regs[reg_addr++];
            }
            else
            {
                hspi1.Instance->DR = 0xFF;
            }
        }
        else
        {
            if (is_read_op)
            {
                /* Майстер продовжує читання (burst read) — підкладаємо наступний регістр */
                hspi1.Instance->DR = bme280_regs[reg_addr++];
            }
            else
            {
                /* Операція запису (наприклад, налаштування 0xF2, 0xF4, 0xF5 або Reset 0xE0) */
                if (reg_addr == 0xE0 && rx_byte == 0xB6)
                {
                    BME280_Init_Registers(); // Soft Reset
                }
                else
                {
                    bme280_regs[reg_addr] = rx_byte;
                }
                /* У режимі запису BME280 очікує пару [Адреса, Дані], тому наступний байт знову буде адресою */
                is_first_byte = 1;
                hspi1.Instance->DR = 0xFF;
            }
        }
    }
}

/* Обробник зовнішнього переривання EXTI4 (пін PA4 - NSS/CS) */
void EXTI4_IRQHandler(void)
{
    if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_4) != RESET)
    {
        __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_4);

        /* Якщо CS перейшов у LOW — початок нової транзакції */
        if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_4) == GPIO_PIN_RESET)
        {
            is_first_byte = 1;
            hspi1.Instance->DR = 0x00; // Очищення буфера передачі
        }
    }
}

/* Налаштування SPI1 у режимі Slave */
static void MX_SPI1_Init(void)
{
    __HAL_RCC_SPI1_CLK_ENABLE();

    hspi1.Instance = SPI1;
    hspi1.Init.Mode = SPI_MODE_SLAVE;
    hspi1.Init.Direction = SPI_DIRECTION_2LINES;
    hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
    hspi1.Init.CLKPolarity = SPI_POLARITY_LOW; // SPI Mode 0 (CPOL=0, CPHA=0)
    hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
    hspi1.Init.NSS = SPI_NSS_HARD_INPUT; // Апаратний контроль CS на PA4
    hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
    hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
    hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;

    HAL_SPI_Init(&hspi1);

    HAL_NVIC_SetPriority(SPI1_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(SPI1_IRQn);
}

/* Налаштування GPIO (PA5, PA6, PA7 для SPI1 + PA4 як EXTI) */
static void MX_GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* PA5 (SCK), PA6 (MISO), PA7 (MOSI) */
    GPIO_InitStruct.Pin = GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* PA4 (NSS) як апаратний вхід SPI1 + переривання по фронту/спаду */
    GPIO_InitStruct.Pin = GPIO_PIN_4;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* Додатково налаштовуємо EXTI на лінію 4 для відстеження спаду CS */
    EXTI->IMR |= EXTI_IMR_MR4;
    EXTI->FTSR |= EXTI_FTSR_TR4; // Спрацювання по спаду (Falling edge)

    HAL_NVIC_SetPriority(EXTI4_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(EXTI4_IRQn);
}

/* Налаштування тактування на 96 МГц від зовнішнього кварцу 25 МГц (Black Pill) */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 25;
    RCC_OscInitStruct.PLL.PLLN = 192;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = 4;
    HAL_RCC_OscConfig(&RCC_OscInitStruct);

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
    HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3);
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}
