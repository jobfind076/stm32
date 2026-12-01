/*
#include "stm32f4xx_hal.h"

SPI_HandleTypeDef hspi1;

uint8_t txData = 0x55; // Фіксований байт для відповіді
uint8_t rxData = 0x00; // Буфер для прийнятого байта

void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);

int main(void) {
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_SPI1_Init();

    // Попередньо завантажуємо txData у регістр зсуву і чекаємо запит від Master
    HAL_SPI_TransmitReceive_IT(&hspi1, &txData, &rxData, 1);

    while (1) {
        // Основний цикл вільний, обмін відбувається апаратно по перериванню
    }
}

// Колбек викликається автоматично після кожного обміну 1 байтом
void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi) {
    if (hspi->Instance == SPI1) {
        // Тут можна обробити прийнятий rxData, якщо потрібно
        
        // Одразу готуємо фіксований байт для наступного запиту
        HAL_SPI_TransmitReceive_IT(&hspi1, &txData, &rxData, 1);
    }
}

// Обробник переривання SPI1 (обов'язково для роботи _IT функцій)
void SPI1_IRQHandler(void) {
    HAL_SPI_IRQHandler(&hspi1);
}

static void MX_SPI1_Init(void) {
    __HAL_RCC_SPI1_CLK_ENABLE();

    hspi1.Instance = SPI1;
    hspi1.Init.Mode = SPI_MODE_SLAVE;
    hspi1.Init.Direction = SPI_DIRECTION_2LINES;
    hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
    hspi1.Init.CLKPolarity = SPI_POLARITY_LOW; // CPOL = 0 (має збігатися з Master)
    hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;     // CPHA = 0 (має збігатися з Master)
    hspi1.Init.NSS = SPI_NSS_HARD_INPUT;       // Апаратний контроль піна CS (PA4)
    hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
    hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
    hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;

    HAL_SPI_Init(&hspi1);

    // Вмикаємо переривання SPI1 в контролері NVIC
    HAL_NVIC_SetPriority(SPI1_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(SPI1_IRQn);
}

static void MX_GPIO_Init(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    // PA4 (NSS), PA5 (SCK), PA6 (MISO), PA7 (MOSI)
    GPIO_InitStruct.Pin = GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}

void SystemClock_Config(void) {
    // Стандартне налаштування тактування (HSI 16 МГц за замовчуванням)
}
*/
