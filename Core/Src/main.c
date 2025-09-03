/* SPWM Implementation for STM32F446RET6
 * Author: Generated Code (Fixed Version)
 * Description: Sinusoidal Pulse Width Modulation using Timer and DMA
 * Hardware: STM32F446RET6 (180MHz max clock)
 * Output: TIM1_CH1 (PA8), TIM1_CH2 (PA9), TIM1_CH3 (PA10)
 * Frequency: 50Hz sine wave with 20kHz carrier frequency
 */

#include "stm32f4xx_hal.h"
#include <math.h>

// Define M_PI if not defined
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// SPWM Configuration
#define SINE_FREQUENCY      50      // 50Hz output frequency
#define CARRIER_FREQUENCY   20000   // 20kHz PWM carrier frequency
#define SINE_SAMPLES        200     // Number of samples per sine wave cycle
#define MODULATION_INDEX    0.9f    // Modulation index (0.0 to 1.0)

// System Configuration
#define SYSTEM_CLOCK        180000000  // 180MHz system clock
#define TIM_PRESCALER       0          // No prescaler
#define TIM_PERIOD          ((SYSTEM_CLOCK / CARRIER_FREQUENCY) - 1)

// Global variables
uint16_t sine_table[SINE_SAMPLES];
uint16_t sine_index = 0;
volatile uint8_t spwm_enable = 1;

// Timer handles - these must be global for HAL functions
TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;

// Function prototypes
void SystemClock_Config(void);
void GPIO_Config(void);
void TIM1_Config(void);
void TIM2_Config(void);
void DMA_Config(void);
void Generate_Sine_Table(void);
void Start_SPWM(void);
void Stop_SPWM(void);
void Error_Handler(void);
void Set_SPWM_Frequency(uint16_t frequency_hz);
void Set_Modulation_Index(float mod_index);

int main(void)
{
    // Initialize HAL
    HAL_Init();
    
    // Configure system clock
    SystemClock_Config();
    
    // Generate sine lookup table
    Generate_Sine_Table();
    
    // Configure peripherals
    GPIO_Config();
    TIM1_Config();
    TIM2_Config();
    DMA_Config();
    
    // Start SPWM generation
    Start_SPWM();
    
    while (1)
    {
        // Main loop - SPWM runs in interrupt/DMA
        // Add your application code here
        
        // Optional: Toggle SPWM on/off
        HAL_Delay(5000);
        Stop_SPWM();
        HAL_Delay(1000);
        Start_SPWM();
    }
}

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    
    // Configure HSE Oscillator and activate PLL
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 8;    // HSE/8 = 1MHz
    RCC_OscInitStruct.PLL.PLLN = 360;  // 1MHz * 360 = 360MHz
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2; // 360MHz/2 = 180MHz
    RCC_OscInitStruct.PLL.PLLQ = 7;
    
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }
    
    // Activate OverDrive mode
    if (HAL_PWREx_EnableOverDrive() != HAL_OK)
    {
        Error_Handler();
    }
    
    // Configure system clocks
    RCC_ClkInitStruct.ClockType = (RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                                   RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2);
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;   // 180MHz
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;    // 45MHz
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;    // 90MHz
    
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
    {
        Error_Handler();
    }
}

void GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    
    // Enable GPIOA clock
    __HAL_RCC_GPIOA_CLK_ENABLE();
    
    // Configure TIM1 channels as alternate function
    GPIO_InitStruct.Pin = GPIO_PIN_8;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF1_TIM1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}

void TIM1_Config(void)
{
    TIM_OC_InitTypeDef sConfigOC = {0};
    TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};
    
    // Enable TIM1 clock
    __HAL_RCC_TIM1_CLK_ENABLE();
    
    // Configure TIM1 for PWM generation
    htim1.Instance = TIM1;
    htim1.Init.Prescaler = TIM_PRESCALER;
    htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim1.Init.Period = TIM_PERIOD;
    htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    
    if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
    {
        Error_Handler();
    }
    
    // Configure PWM channels
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
    sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
    
    // Configure all three channels
    if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
    {
        Error_Handler();
    }
    if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
    {
        Error_Handler();
    }
    if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_3) != HAL_OK)
    {
        Error_Handler();
    }
    
    // Configure break and dead time (for motor control applications)
    sBreakDeadTimeConfig.OffStateRunMode = TIM_OSSR_DISABLE;
    sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
    sBreakDeadTimeConfig.LockLevel = TIM_LOCKLEVEL_OFF;
    sBreakDeadTimeConfig.DeadTime = 0;
    sBreakDeadTimeConfig.BreakState = TIM_BREAK_DISABLE;
    sBreakDeadTimeConfig.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
    sBreakDeadTimeConfig.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
    
    if (HAL_TIMEx_ConfigBreakDeadTime(&htim1, &sBreakDeadTimeConfig) != HAL_OK)
    {
        Error_Handler();
    }
}

void TIM2_Config(void)
{
    // Enable TIM2 clock
    __HAL_RCC_TIM2_CLK_ENABLE();
    
    // Calculate timer settings for sine wave frequency
    uint32_t timer_frequency = SINE_FREQUENCY * SINE_SAMPLES;
    uint32_t prescaler = (SYSTEM_CLOCK / 2) / (65536 * timer_frequency);
    uint32_t period = ((SYSTEM_CLOCK / 2) / (prescaler + 1) / timer_frequency) - 1;
    
    // Configure TIM2 for sine wave timing
    htim2.Instance = TIM2;
    htim2.Init.Prescaler = prescaler;
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = period;
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    
    if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
    {
        Error_Handler();
    }
    
    // Enable TIM2 update interrupt
    HAL_NVIC_SetPriority(TIM2_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
}

void DMA_Config(void)
{
    // Enable DMA2 clock
    __HAL_RCC_DMA2_CLK_ENABLE();
    
    // DMA configuration will be handled by HAL_TIM_PWM_Start_DMA if needed
    // For this implementation, we'll use interrupt-based updates
}

void Generate_Sine_Table(void)
{
    for (int i = 0; i < SINE_SAMPLES; i++)
    {
        // Calculate sine value (-1 to +1)
        float sine_val = sinf(2.0f * M_PI * i / SINE_SAMPLES);
        
        // Apply modulation index and convert to PWM duty cycle
        // Bipolar SPWM: duty = 50% + (modulation_index * sine_val * 50%)
        float duty_cycle = 0.5f + (MODULATION_INDEX * sine_val * 0.5f);
        
        // Convert to timer compare value
        sine_table[i] = (uint16_t)(duty_cycle * TIM_PERIOD);
        
        // Ensure value is within valid range
        if (sine_table[i] > TIM_PERIOD)
            sine_table[i] = TIM_PERIOD;
    }
}

void Start_SPWM(void)
{
    spwm_enable = 1;
    sine_index = 0;
    
    // Start PWM on all channels using proper handle
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    //HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
    //HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);
    
    // Start timing timer with interrupt
    HAL_TIM_Base_Start_IT(&htim2);
}

void Stop_SPWM(void)
{
    //spwm_enable = 0;
    
    // Stop timing timer
    //HAL_TIM_Base_Stop_IT(&htim2);
    
    // Stop PWM on all channels
    //HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_1);
    //HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_2);
    //HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_3);
}

// TIM2 Update Interrupt Handler - Updates PWM duty cycles
void TIM2_IRQHandler(void)
{
    if (__HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_IT(&htim2, TIM_IT_UPDATE);
        
        if (spwm_enable)
        {
            // Update PWM duty cycles for three-phase SPWM
            // Phase A (0°)
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, sine_table[sine_index]);
            
            // Phase B (120°)
            uint16_t phase_b_index = (sine_index + (SINE_SAMPLES / 3)) % SINE_SAMPLES;
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, sine_table[phase_b_index]);
            
            // Phase C (240°)
            uint16_t phase_c_index = (sine_index + (2 * SINE_SAMPLES / 3)) % SINE_SAMPLES;
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, sine_table[phase_c_index]);
            
            // Increment sine table index
            sine_index = (sine_index + 1) % SINE_SAMPLES;
        }
    }
}

// Error handler
void Error_Handler(void)
{
    // Turn on LED or handle error
    __disable_irq();
    while (1)
    {
        // Error handling code - could toggle LED, send debug message, etc.
    }
}

// Optional: Additional utility functions for runtime control
void Set_SPWM_Frequency(uint16_t frequency_hz)
{
    if (frequency_hz > 0 && frequency_hz <= 1000)
    {
        // Recalculate TIM2 period for new frequency
        uint32_t timer_frequency = frequency_hz * SINE_SAMPLES;
        uint32_t prescaler = (SYSTEM_CLOCK / 2) / (65536 * timer_frequency);
        uint32_t period = ((SYSTEM_CLOCK / 2) / (prescaler + 1) / timer_frequency) - 1;
        
        // Stop timer, reconfigure, and restart
        HAL_TIM_Base_Stop_IT(&htim2);
        htim2.Init.Prescaler = prescaler;
        htim2.Init.Period = period;
        HAL_TIM_Base_Init(&htim2);
        HAL_TIM_Base_Start_IT(&htim2);
    }
}

void Set_Modulation_Index(float mod_index)
{
    if (mod_index >= 0.0f && mod_index <= 1.0f)
    {
        // Regenerate sine table with new modulation index
        for (int i = 0; i < SINE_SAMPLES; i++)
        {
            float sine_val = sinf(2.0f * M_PI * i / SINE_SAMPLES);
            float duty_cycle = 0.5f + (mod_index * sine_val * 0.5f);
            sine_table[i] = (uint16_t)(duty_cycle * TIM_PERIOD);
            
            if (sine_table[i] > TIM_PERIOD)
                sine_table[i] = TIM_PERIOD;
        }
    }
}