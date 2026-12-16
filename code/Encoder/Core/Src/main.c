/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    main.c
  * @brief   Motor DC "modo espejo" — interfaz de sensor
  *          Encoder Hall (JGA25-370, 11 PPR x 46.8) -> TIM2 (modo encoder, x4)
  *          -> posición en volts (1 V = 30°) -> DAC1_OUT1 (PA4) -> U1B -> y
  *
  *  MCU: STM32H523CET6 (WeAct Black Pill)
  *
  *  El micro SOLO convierte el encoder a voltaje. El observador y el
  *  controlador son analógicos (TL084).
  *
  *  Configuración en CubeMX (.ioc):
  *   - TIM2: Combined Channels = Encoder Mode
  *       Encoder Mode = TI1 and TI2, Prescaler = 0, Period = 0xFFFFFFFF
  *       IC1/IC2 Polarity = Rising, Input Filter = 10
  *       Pines: PA0 = TIM2_CH1 (canal A), PA1 = TIM2_CH2 (canal B)
  *   - DAC1: OUT1 = "Connected to external pin only" (PA4)
  *       Output Buffer = ENABLE ; Trigger = None
  *   - TIM6: Activated, NVIC "TIM6 global interrupt" = Enabled
  *       (prescaler y periodo se calculan en el código para 10 kHz)
  *   - SYS: Debug = Serial Wire
  *
  *  NOTA (buffer del DAC): con el buffer activado la salida útil es
  *  ~0.2 V … ~3.1 V. U1B está ajustado para que ese rango cubra ±5.4 V,
  *  así PA4 maneja directo R3 = 22 kΩ (sin seguidor).
  *
  *  Escalas:
  *   cuentas por vuelta del eje de salida = 11 * 46.8 * 4 = 2059.2
  *   cuentas por volt (1 V = 30°)          = 2059.2 / 12   = 171.6
  *   ajuste U1B (R3 22k, R4 68.1k a -5V, R5 84.5k)  [Rev D]:
  *        y = 6.204 - 3.841 * Vdac ->   Vdac = (6.204 - y) / 3.841
  *        Vdac = 0.2 V -> y = +5.44 V ;  Vdac = 3.1 V -> y = -5.70 V
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"

/* USER CODE BEGIN Includes */
#include <stdint.h>
/* USER CODE END Includes */

/* USER CODE BEGIN PD */
#define CUENTAS_POR_VUELTA   (11.0f * 46.8f * 4.0f)        /* 2059.2 */
#define CUENTAS_POR_VOLT     (CUENTAS_POR_VUELTA / 12.0f)  /* 171.6  */
#define Y_MAX_V              5.4f        /* límite de y en volts          */
#define AJ_OFFSET            6.204f      /* y = AJ_OFFSET - AJ_GAIN*Vdac  */
#define AJ_GAIN              3.841f
#define VREF_DAC             3.30f       /* VDDA/VREF+ de la placa        */
#define VDAC_MIN             0.20f       /* rango útil con buffer activado */
#define VDAC_MAX             3.10f
#define ENC_SIGNO            (+1)        /* +1 / -1: cambiar si el motor se desboca */
#define F_MUESTREO_HZ        10000U      /* actualización del DAC         */
/* USER CODE END PD */

DAC_HandleTypeDef hdac1;
TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim6;

/* USER CODE BEGIN PV */
/* Variables para ver en "Live Expressions" del depurador */
volatile int32_t  g_cuentas  = 0;   /* cuentas del encoder (con signo)   */
volatile float    g_y_volts  = 0.f; /* posición en volts (1 V = 30°)     */
volatile float    g_grados   = 0.f; /* posición en grados                */
volatile uint32_t g_dac_code = 0;   /* código escrito al DAC (0..4095)   */
volatile uint8_t  g_saturado = 0;   /* 1 si y llegó a ±Y_MAX_V           */
/* USER CODE END PV */

void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM2_Init(void);
static void MX_TIM6_Init(void);
static void MX_DAC1_Init(void);

/* USER CODE BEGIN PFP */
static inline uint32_t volts_a_codigo_dac(float y);
/* USER CODE END PFP */

/* USER CODE BEGIN 0 */
/* Convierte la posición deseada y (V) al código del DAC de 12 bits */
static inline uint32_t volts_a_codigo_dac(float y)
{
  float vdac = (AJ_OFFSET - y) / AJ_GAIN;          /* 0.2 … 3.1 V        */
  if (vdac < VDAC_MIN)  vdac = VDAC_MIN;
  if (vdac > VDAC_MAX)  vdac = VDAC_MAX;
  return (uint32_t)(vdac * 4095.0f / VREF_DAC + 0.5f);
}

/* Pone el cero en la posición actual del motor */
static void encoder_cero(void)
{
  __HAL_TIM_SET_COUNTER(&htim2, 0);
}
/* USER CODE END 0 */

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_TIM2_Init();
  MX_TIM6_Init();
  MX_DAC1_Init();

  /* USER CODE BEGIN 2 */
  /* DAC en y = 0 V antes de arrancar (evita un salto al encender) */
  HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, volts_a_codigo_dac(0.0f));
  HAL_DAC_Start(&hdac1, DAC_CHANNEL_1);

  /* Encoder en cuadratura (cuenta por hardware, sin interrupciones) */
  HAL_TIM_Encoder_Start(&htim2, TIM_CHANNEL_ALL);
  encoder_cero();                       /* cero = posición al encender */

  /* Base de tiempo de 10 kHz para actualizar el DAC */
  HAL_TIM_Base_Start_IT(&htim6);
  /* USER CODE END 2 */

  while (1)
  {
    /* USER CODE BEGIN 3 */
    /* Todo el trabajo ocurre en la interrupción de TIM6.
       Aquí podría ir un LED de vida o un botón para re-centrar con
       encoder_cero(). */
    __WFI();
    /* USER CODE END 3 */
  }
}

/* USER CODE BEGIN 4 */
/* Interrupción cada 100 µs: lee el encoder y actualiza el DAC */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    /* TIM2 es de 32 bits: el cast a int32_t da cuentas con signo */
    int32_t cnt = ENC_SIGNO * (int32_t)__HAL_TIM_GET_COUNTER(&htim2);
    float   y   = (float)cnt / CUENTAS_POR_VOLT;

    uint8_t sat = 0;
    if (y >  Y_MAX_V) { y =  Y_MAX_V; sat = 1; }
    if (y < -Y_MAX_V) { y = -Y_MAX_V; sat = 1; }

    uint32_t code = volts_a_codigo_dac(y);
    if (HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, code) != HAL_OK)
    {
      Error_Handler();
    }

    g_cuentas  = cnt;
    g_y_volts  = y;
    g_grados   = y * 30.0f;
    g_dac_code = code;
    g_saturado = sat;
  }
}
/* USER CODE END 4 */

/* ---------------------------------------------------------------------------
 * Lo siguiente lo genera CubeMX. Si generas el proyecto con el .ioc,
 * conserva el SystemClock_Config que te dé CubeMX y copia solo las
 * secciones USER CODE. Estas versiones son equivalentes a mano.
 * -------------------------------------------------------------------------*/

/* Reloj: HSI 64 MHz sin PLL (suficiente para esta tarea).
   Si CubeMX te configura 250 MHz con PLL, úsalo: el código se adapta. */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);
  while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
  RCC_OscInitStruct.HSIDiv              = RCC_HSI_DIV1;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) Error_Handler();

  RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                     RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2 |
                                     RCC_CLOCKTYPE_PCLK3;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) Error_Handler();
}

/* TIM2 en modo encoder x4 con filtro de entrada contra pulsos falsos */
static void MX_TIM2_Init(void)
{
  TIM_Encoder_InitTypeDef sConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  htim2.Instance               = TIM2;
  htim2.Init.Prescaler         = 0;
  htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim2.Init.Period            = 0xFFFFFFFF;          /* 32 bits */
  htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

  sConfig.EncoderMode  = TIM_ENCODERMODE_TI12;           /* cuadratura x4 */
  sConfig.IC1Polarity  = TIM_ICPOLARITY_RISING;
  sConfig.IC1Selection = TIM_ICSELECTION_DIRECTTI;
  sConfig.IC1Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC1Filter    = 10;                             /* 0..15 */
  sConfig.IC2Polarity  = TIM_ICPOLARITY_RISING;
  sConfig.IC2Selection = TIM_ICSELECTION_DIRECTTI;
  sConfig.IC2Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC2Filter    = 10;
  if (HAL_TIM_Encoder_Init(&htim2, &sConfig) != HAL_OK) Error_Handler();

  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK) Error_Handler();
}

/* TIM6: interrupción a F_MUESTREO_HZ, calculada con el reloj real */
static void MX_TIM6_Init(void)
{
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  uint32_t ftim = HAL_RCC_GetPCLK1Freq();               /* APB1 sin divisor */

  htim6.Instance               = TIM6;
  htim6.Init.Prescaler         = (ftim / 1000000U) - 1U; /* 1 MHz */
  htim6.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim6.Init.Period            = (1000000U / F_MUESTREO_HZ) - 1U;  /* 99 */
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_Base_Init(&htim6) != HAL_OK) Error_Handler();

  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig) != HAL_OK) Error_Handler();
}

/* DAC1 canal 1 en PA4, con buffer (maneja directo R3 = 22 kΩ) */
static void MX_DAC1_Init(void)
{
  DAC_ChannelConfTypeDef sConfig = {0};

  hdac1.Instance = DAC1;
  if (HAL_DAC_Init(&hdac1) != HAL_OK) Error_Handler();

  sConfig.DAC_HighFrequency           = DAC_HIGH_FREQUENCY_INTERFACE_MODE_AUTOMATIC;
  sConfig.DAC_DMADoubleDataMode       = DISABLE;
  sConfig.DAC_SignedFormat            = DISABLE;
  sConfig.DAC_SampleAndHold           = DAC_SAMPLEANDHOLD_DISABLE;
  sConfig.DAC_Trigger                 = DAC_TRIGGER_NONE;
  sConfig.DAC_OutputBuffer            = DAC_OUTPUTBUFFER_ENABLE;
  sConfig.DAC_ConnectOnChipPeripheral = DAC_CHIPCONNECT_EXTERNAL;
  sConfig.DAC_UserTrimming            = DAC_TRIMMING_FACTORY;
  if (HAL_DAC_ConfigChannel(&hdac1, &sConfig, DAC_CHANNEL_1) != HAL_OK) Error_Handler();
}

static void MX_GPIO_Init(void)
{
  __HAL_RCC_GPIOA_CLK_ENABLE();   /* PA0, PA1 (TIM2) y PA4 (DAC): los configura el MSP */
  __HAL_RCC_GPIOH_CLK_ENABLE();
}

void Error_Handler(void)
{
  __disable_irq();
  while (1) {}
}